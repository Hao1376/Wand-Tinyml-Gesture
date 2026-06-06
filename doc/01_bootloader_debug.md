# Bootloader printf 死机调试记录

## 问题现象

在调试 Bootloader 阶段遇到两个异常现象：

1. `HAL_Delay()` 后程序进入 `Infinite_Loop`
2. `HAL_UART_Transmit()` 可以正常发送，但 `printf("TEST\r\n")` 会导致死机

调试器暂停后发现 PC 指向：

```text
PC = 0x08000590
```

------

## 定位过程

### 1. 反汇编定位死机位置

使用 `objdump` 查看 `0x08000590` 对应符号：

```bash
arm-none-eabi-objdump -d bootloader.elf | grep -A5 "0800059"
```

输出：

```text
08000590 <ADC_IRQHandler>:
 8000590: e7fe   b.n 8000590 <ADC_IRQHandler>
```

说明程序并不是普通 HardFault，而是进入了默认中断处理函数。

继续查看符号表：

```bash
arm-none-eabi-nm bootloader.elf | grep ADC_IRQHandler
```

输出：

```text
08000590 W ADC_IRQHandler
```

`W` 表示 Weak Symbol，说明真正的 `ADC_IRQHandler` 没有被链接进最终 ELF，当前使用的是启动文件中的弱别名。

------

## 根因分析

### 1. 中断处理函数被放进静态库

当时工程中将 `stm32f4xx_it.c` 编进了 `Hal_Config_Lib.a`。

但中断函数是由向量表引用的：

```asm
.word ADC_IRQHandler
```

这类引用不会像普通函数调用一样触发 GNU ld 从静态库中提取目标文件。因此 `stm32f4xx_it.c.o` 没有被拉入链接，最终 `ADC_IRQHandler` 仍然是启动文件里的 weak alias。

结果是：一旦某个异常或中断被触发，就会进入默认死循环。

------

### 2. printf 相关 syscall 也存在类似问题

`printf()` 依赖 newlib/newlib-nano 的底层 syscall，例如：

- `_write`
- `_sbrk`
- `_close`
- `_fstat`

如果 `syscalls.c` 也被放进静态库，链接器同样可能不会主动提取，导致标准库 fallback stub 生效。

当 `printf()` 内部触发缓冲区分配或 `_sbrk()` 行为异常时，就可能进入错误路径，最终表现为程序卡死。

------

### 3. 链接脚本中 `.data` 边界错误

后续检查链接脚本时还发现 `.data` 初始化边界存在问题：

```ld
.data : { ... } >RAM AT> FLASH

tdata : ALIGN(4)
{
    ...
    _edata = .;
}
```

`_edata` 被定义在 `.tdata` 末尾，而不是 `.data` 末尾。

启动文件复制 `.data` 时依赖：

```asm
ldr r0, =_sdata
ldr r1, =_edata
ldr r2, =_sidata
```

如果 `_edata` 指向错误位置，会导致 `.data` 初始化范围异常，影响全局变量和 HAL 句柄状态。

------

## 修复方案

### 1. 中断文件和 syscall 文件直接参与链接

不要把以下文件仅作为静态库成员参与链接：

```text
stm32f4xx_it.c
syscalls.c
sysmem.c
startup_stm32f407xx.s
```

而是直接加入最终可执行目标：

```cmake
add_executable(bootloader
    startup_stm32f407xx.s
    stm32f4xx_it.c
    syscalls.c
    sysmem.c
    ...
)
```

这样可以确保：

- 中断处理函数以强符号进入 ELF
- syscall 覆盖标准库默认 stub
- 向量表引用到正确的 handler

------

### 2. 修正 `.data` / `.tdata` 边界

确保 `_edata` 只表示 `.data` 段结束：

```ld
.data :
{
    _sdata = .;
    *(.data)
    *(.data*)
    . = ALIGN(4);
    _edata = .;
} >RAM AT> FLASH
```

如果使用 `.tdata`，应单独定义 TLS 段，不要覆盖 `_edata`。

------

### 3. 去掉 `--allow-multiple-definition`

项目中曾同时存在多个 `_sbrk` 实现：

```text
syscalls.c: caddr_t _sbrk(int incr)
sysmem.c:   void *_sbrk(ptrdiff_t incr)
```

不应该用 `--allow-multiple-definition` 掩盖冲突，而应该保留唯一实现，避免链接器选择不确定。

------

## 验证方法

重新编译后检查符号：

```bash
arm-none-eabi-nm bootloader.elf | grep ADC_IRQHandler
```

期望：

```text
0800xxxx T ADC_IRQHandler
```

`T` 表示强符号，说明真正的中断处理函数已经进入 ELF。

检查 syscall：

```bash
arm-none-eabi-nm bootloader.elf | grep _sbrk
arm-none-eabi-nm bootloader.elf | grep _write
```

确认它们来自自己的实现，而不是标准库 stub。

------

## 总结

这次问题的核心不是 UART 或 `printf()` 本身，而是 Bootloader 工程链接方式不正确。

主要教训：

1. 中断处理函数不适合只放在静态库中等待链接器提取
2. syscall 文件应直接参与最终链接，避免 newlib fallback stub 生效
3. 链接脚本中的 `_sdata/_edata/_sidata` 必须严格对应 `.data` 初始化范围
4. 遇到 `Infinite_Loop` 应优先查看 PC 和符号表，而不是盲目怀疑外设

