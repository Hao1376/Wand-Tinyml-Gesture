# STM32 Bootloader 死机问题调试分析笔记

## 问题现象

1. `HAL_Delay()` 死机，进入 `Infinite_Loop`
2. `HAL_UART_Transmit` 直接发送正常，但 `printf("TEST\r\n")` 死机
3. 死机时 PC 指向 `0x08000590`

---

## 调试过程与分析思路

### 第一步：确定死机位置

**方法**：读取 PC（程序计数器）值

```bash
# 用户提供的 PC 值
PC = 0x08000590
```

**分析**：
- `0x0800xxxx` 是 Flash 地址范围（STM32F4 的 Flash 从 0x08000000 开始）
- 说明死机在代码段，不是 HardFault 进 bootloader

**反汇编查看该地址**：

```bash
arm-none-eabi-objdump -d bootloader.elf | grep -A5 "0800059"
```

**输出**：
```
08000590 <ADC_IRQHandler>:
 8000590:       e7fe            b.n     8000590 <ADC_IRQHandler>
```

**关键发现**：
- `b.n 8000590` 是 **无条件跳转自身**，即无限循环
- 这是 `Default_Handler` 的标准实现（启动文件里的 `Infinite_Loop`）
- 意味着 **ADC_IRQHandler 没有实际处理函数，用了默认的弱别名**

---

### 第二步：为什么 ADC_IRQHandler 没有实现？

**检查符号表**：

```bash
arm-none-eabi-nm bootloader.elf | grep ADC_IRQHandler
```

**输出**：
```
08000590 W ADC_IRQHandler
```

**关键发现**：
- `W` = Weak symbol（弱符号）
- 说明 `stm32f4xx_it.c` 里实现的 `ADC_IRQHandler` 没有被链接进去
- 实际使用的是启动文件里的弱别名（指向 `Default_Handler`）

**为什么没链接进去？**

`stm32f4xx_it.c` 被编进了 `Hal_Config_Lib.a` 静态库。

**GNU ld 静态库链接规则**：
```
链接器从左到右扫描目标文件和库：
1. 遇到目标文件（.o）：全部链接进去
2. 遇到静态库（.a）：只提取解决当前未定义符号的目标文件
```

`ADC_IRQHandler` 是中断向量表直接调用的：
```asm
.word ADC_IRQHandler  @ 在向量表里，不是函数调用
```

链接器不认为 `ADC_IRQHandler` 是"未定义的符号需要解决"，所以**不会从静态库里提取** `stm32f4xx_it.c.o`。

---

### 第三步：为什么 printf 会触发 ADC 中断？

**根本问题：.data 段初始化失败**

查看链接脚本的 `.data` 和 `.tdata` 段：

```ld
.data : { ... } >RAM AT> FLASH

tdata : ALIGN(4)   @ 独立的 TLS 段
{
    ...
    _edata = .;     @ 错误！_edata 在 .tdata 里
}
```

**启动代码的初始化逻辑**（startup_stm32f407xx.s）：
```asm
ldr r0, =_sdata     @ RAM 中 .data 起始
ldr r1, =_edata     @ RAM 中 .data 结束（应该是，但实际错了）
ldr r2, =_sidata    @ Flash 中初始值起始

LoopCopyDataInit:
    ldr r4, [r2, r3]
    str r4, [r0, r3]
    adds r3, r3, #4
    adds r4, r0, r3
    cmp r4, r1
    bcc LoopCopyDataInit
```

**问题**：
- `_edata` 被定义在 `.tdata` 段末尾，不是 `.data` 段末尾
- 如果 `.tdata` 在 `.data` 之后，`_edata` 包含了 `.tdata` 的大小
- 导致复制范围错误，或者 `.data` 的初始值根本没复制

**后果**：
- 全局变量（`force_ota`、`huart1` 等）的初始值是垃圾
- `HAL_Init()` 依赖这些变量，状态混乱
- 可能意外使能了 ADC 中断，或者 NVIC 状态错误

---

### 第四步：printf 死机的完整链条

```
printf("TEST\r\n")
    ↓
newlib-nano 的 printf 内部需要格式化缓冲区
    ↓
malloc(size)  // 第一次调用会初始化堆
    ↓
_sbrk(incr)   // 扩展堆
    ↓
问题1：如果 _sbrk 返回 -1（失败）
    ↓
malloc 返回 NULL
    ↓
printf 内部走错误路径，可能调用 abort() 或产生未定义行为
    ↓
触发异常，进入某个未实现的中断处理
    ↓
ADC_IRQHandler（或其他）是弱别名，指向 Default_Handler
    ↓
Infinite_Loop（死循环）
```

**_sbrk 为什么会失败？**

项目里有两个 `_sbrk` 实现：
1. `syscalls.c`：`caddr_t _sbrk(int incr)`
2. `sysmem.c`：`void *_sbrk(ptrdiff_t incr)`

加上 `--allow-multiple-definition`，链接器随机选一个，可能选到行为错误的那个。

---

### 第五步：静态库 vs 直接编译的区别

**静态库的问题**：

| 场景 | 结果 |
|------|------|
| `stm32f4xx_it.c` 在 `Hal_Config_Lib.a` | `ADC_IRQHandler` 等中断函数不会被链接，用弱别名 |
| `syscalls.c` 在 `Hal_Config_Lib.a` | `_sbrk/_write` 等 syscall 不会被链接，标准库 stub 生效 |

**直接编译的优势**：

```cmake
add_executable(bootloader
    startup_stm32f407xx.s
    syscalls.c          # 直接编译：强符号，优先链接
    stm32f4xx_it.c      # 直接编译：强符号，覆盖弱别名
)
```

- 目标文件（.o）全部链接进去
- 强符号自动覆盖弱符号
- syscall 在标准库之前定义，不会被 stub 覆盖

---

## 关键调试技巧总结

### 1. 确定死机位置
```bash
# 查看 PC 对应的符号
arm-none-eabi-objdump -d bootloader.elf | grep "地址"

# 查看符号属性（强/弱）
arm-none-eabi-nm bootloader.elf | grep 符号名
# T = Text 段（强符号）
# W = Weak（弱符号）
# U = Undefined（未定义）
```

### 2. 检查向量表位置
```bash
grep "\.isr_vector" bootloader.map
# 应该在 0x08000000

arm-none-eabi-nm bootloader.elf | grep g_pfnVectors
```

### 3. 检查链接顺序
```bash
# 查看实际链接命令（CMake 会输出）
# 关注：
# 1. 哪些文件直接编译（.o 文件）
# 2. 哪些文件来自静态库（.a 文件）
# 3. 标准库（-lc -lgcc 等）在什么位置
```

### 4. 汇编指令识别

| 指令 | 含义 |
|------|------|
| `b.n 8000590` | 无条件跳转（自身 = 死循环）|
| `e7fe` |  Thumb 编码的 `b.n` 自身（无限循环）|
| `bl` | 带链接的跳转（函数调用）|
| `bx lr` | 返回（跳转到 LR 寄存器）|

### 5. 弱符号覆盖规则

```
强符号（目标文件直接编译）> 弱符号（.weak + .thumb_set）
```

如果中断处理函数是 `W`（弱符号），说明：
- 实现没有被链接进去
- 或者实现也是弱符号（重复定义时）

---

## 修复后的验证方法

```bash
# 1. 编译
python build/make.py bootloader --fresh

# 2. 检查 ADC_IRQHandler 变成强符号
arm-none-eabi-nm bootloader.elf | grep ADC_IRQHandler
# 期望输出：0800xxxx T ADC_IRQHandler（T 不是 W）

# 3. 检查 _sbrk 是否存在且不是 Weak
arm-none-eabi-nm bootloader.elf | grep _sbrk
# 期望输出：0800xxxx T _sbrk

# 4. 烧录测试
# 如果还死机，查看新的 PC 值，重复分析流程
```

---

## 核心教训

1. **静态库不适合放中断处理函数和 syscall** —— 链接器可能不提取
2. **不要滥用 `--allow-multiple-definition`** —— 掩盖真正的符号冲突
3. **链接脚本的 `_edata` 必须对应 `.data` 实际结束** —— 否则全局变量初始化失败
4. **遇到 `Infinite_Loop` 先查 PC** —— 确定是哪个中断/异常没处理
5. **弱符号（W）= 链接问题信号** —— 强符号实现没被拉进来
