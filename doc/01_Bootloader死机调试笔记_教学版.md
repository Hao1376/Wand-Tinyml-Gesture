# Bootloader 死机调试 — 教学版

> **面向对象**：刚学完 GPIO/UART 外设驱动，第一次接触链接器、静态库、启动流程的嵌入式学生。
>
> **前置要求**：会用 C 语言写 STM32 程序，知道 HAL 库基本用法，会用 Keil/STM32CubeIDE 或 CMake 编译烧录。
>
> **学完你将掌握**：
> - STM32 上电后到底发生了什么（启动代码的每一步）
> - 链接器如何处理静态库（`.a` 文件）——为什么有些函数"消失"了
> - 弱符号（Weak Symbol）机制——中断处理函数为什么变成死循环
> - `printf` 为什么会导致死机——`_sbrk`/`malloc` 的底层原理
> - 一套系统的"死机排查方法论"

---

## 目录

1. [前置知识：你必须先懂这些](#1-前置知识你必须先懂这些)
2. [问题复现：从现象到线索](#2-问题复现从现象到线索)
3. [知识深潜：启动代码到底做了什么](#3-知识深潜启动代码到底做了什么)
4. [知识深潜：链接器与静态库的"隐形规则"](#4-知识深潜链接器与静态库的隐形规则)
5. [知识深潜：弱符号与中断向量表](#5-知识深潜弱符号与中断向量表)
6. [知识深潜：printf 的内部世界](#6-知识深潜printf-的内部世界)
7. [调试方法论：一步步缩小范围的思路](#7-调试方法论一步步缩小范围的思路)
8. [工具箱：你应该记住的命令](#8-工具箱你应该记住的命令)
9. [举一反三：这套知识还能用在哪](#9-举一反三这套知识还能用在哪)

---

## 1. 前置知识：你必须先懂这些

### 1.1 编译链接的基本流程

你写了一个 `.c` 文件，点"编译"，然后程序就跑到板子上了。但中间到底发生了什么？

```
你的代码 (main.c, stm32f4xx_it.c, syscalls.c)
       │
       ▼  预处理 (gcc -E)
       │  展开 #include，处理 #ifdef
       ▼  编译 (gcc -c)
       │  每个文件生成一个 .o 文件（目标文件）
       │  main.o, stm32f4xx_it.o, syscalls.o
       ▼  归档 (ar rcs)
       │  多个 .o 可以打包成一个 .a（静态库）
       │  Hal_Config_Lib.a ← 包含 stm32f4xx_it.o + syscalls.o
       ▼  链接 (ld)
       │  把所有 .o 和 .a 合并成一个 .elf
       │  解决所有的函数调用、变量引用
       │  分配每个函数/变量在内存中的地址
       ▼  烧录
       │  把 .elf 转成 .bin/.hex
       │  通过 ST-Link/J-Link 写入 Flash
       ▼  运行
          MCU 从 Reset_Handler 开始执行
```

**关键理解**：`.o` 和 `.a` 是不同东西。

| 文件类型 | 全名 | 类比 | 特点 |
|---------|------|------|------|
| `.o` | 目标文件 (Object) | 一个零件 | 一个 `.c` 文件编译后生成一个 `.o`，里面包含所有函数和变量 |
| `.a` | 静态库 (Archive) | 一个零件盒 | 多个 `.o` 打包在一起，链接时按需提取 |

**链接器对待 `.o` 和 `.a` 的态度完全不同：**
- 遇到 `.o`：**全部链接进去**，不管用没用到
- 遇到 `.a`：**只提取"被需要"的 `.o`**

这个区别是本文所有问题的根源。记住它。

### 1.2 STM32 上电后发生了什么

当你按下复位键（或上电），CPU 并不是直接跳到 `main()`。它经历了一系列步骤：

```
上电
 │
 ├─ 第0步：硬件自动做以下事情
 │    ├─ 从 0x00000000（或 0x08000000 通过 VTOR 映射）读出 MSP 初始值
 │    │   → 这是栈指针，告诉 CPU "栈从哪个地址开始"
 │    ├─ 从 0x00000004 读出 Reset_Handler 的地址
 │    │   → 这是复位向量，告诉 CPU "第一条指令在哪"
 │    └─ 跳转到 Reset_Handler
 │
 ├─ 第1步：Reset_Handler（启动文件 startup_stm32f407xx.s）
 │    ├─ 设置 SP（栈指针）—— 其实硬件已经做了，这里再确认一次
 │    ├─ 调用 SystemInit()
 │    │   ├─ 配置系统时钟（PLL 等）
 │    │   ├─ 配置 FPU（如果有的话）
 │    │   └─ 设置 SCB->VTOR（中断向量表地址）
 │    │
 │    ├─ 复制 .data 段（从 Flash 到 RAM）
 │    │   for (addr = _sdata; addr < _edata; addr++) *addr = *flash_addr++;
 │    │   ↑ 把全局变量的初始值从 Flash 搬到 RAM
 │    │
 │    ├─ 清零 .bss 段
 │    │   for (addr = _sbss; addr < _ebss; addr++) *addr = 0;
 │    │   ↑ 把未初始化的全局变量全部清零
 │    │
 │    ├─ 调用 __libc_init_array() ← C++ 全局构造函数在这里执行
 │    │
 │    └─ 调用 main()
 │
 └─ 后续：main() 里的代码
      ├─ HAL_Init()
      ├─ SystemClock_Config()
      ├─ 外设初始化...
      └─ while(1) { ... }
```

**关键理解**：`.data` 段复制是启动过程中最容易出错的一步。如果 `_edata` 的值不对，复制范围就会出错，导致全局变量初始化值变成垃圾。

### 1.3 中断向量表是什么

```
地址          内容
─────────────────────────────────
0x08000000    MSP 初始值（栈顶地址）
0x08000004    Reset_Handler 地址  ← 复位向量
0x08000008    NMI_Handler 地址
0x0800000C    HardFault_Handler 地址
...
0x080001A8    ADC_IRQHandler 地址  ← 本文的关键
...
```

这个表存在 Flash 的最前面。当某个中断发生时，CPU 会去这个表里找到对应的处理函数地址，然后跳过去执行。

**如果表里的地址指向 `Default_Handler`（一个死循环函数），那就意味着这个中断没有实际的处理函数**——一旦触发，程序就永远卡在死循环里。

### 1.4 机器码基础：怎么看汇编

你不需要会写汇编，但需要能读懂最基本的指令：

| 汇编指令 | 机器码（示例）| 含义 | 人话 |
|---------|--------------|------|------|
| `b.n 8000590` | `e7fe` | 无条件跳转到 0x8000590 | 跳到自身 = 死循环 |
| `bl func` | `f7ff...` | 带链接的跳转（函数调用）| 调用函数，返回地址保存在 LR |
| `bx lr` | `4770` | 跳转到 LR 中的地址 | 函数返回 |
| `push {r4-r7, lr}` | `b5f0` | 压栈 | 保存寄存器到栈 |
| `pop {r4-r7, pc}` | `bdf0` | 出栈 | 恢复寄存器，同时跳转到弹出的 PC |

**判断是否死循环的方法**：如果看到 `b.n` 后面的地址 = 当前的地址，那就是跳到自己，永远出不来。

---

## 2. 问题复现：从现象到线索

### 2.1 现象

```
现象1: HAL_Delay() 死机，程序卡在 Infinite_Loop
现象2: HAL_UART_Transmit 直接发送正常
现象3: printf("TEST\r\n") 死机
现象4: 死机时 PC = 0x08000590
```

### 2.2 第一步：看 PC 在哪里

PC（Program Counter）= CPU 当前正在执行的指令的地址。

```
PC = 0x08000590
     ↑
     └─ 0x0800 开头 = Flash 地址范围（STM32F4 的 Flash 从 0x08000000 开始）
```

**结论**：程序死在了 Flash 中的代码段，不是 HardFault（HardFault 会有特殊的中断号）。

### 2.3 第二步：反汇编查看这个地址

```bash
arm-none-eabi-objdump -d bootloader.elf | grep -A5 "0800059"
```

输出：
```
08000590 <ADC_IRQHandler>:
  8000590:       e7fe            b.n     8000590 <ADC_IRQHandler>
```

**解读**：`e7fe` = Thumb 编码的 `b.n`（无条件跳转），跳转目标是 `0x8000590` = 自身。这就是一个无限循环。

**结论**：程序跳到了 `ADC_IRQHandler`，但这个函数的实现就是死循环（`Default_Handler`），说明真正的 `ADC_IRQHandler` 没有被链接进去。

---

## 3. 知识深潜：启动代码到底做了什么

### 3.1 .data 段复制——最容易被忽视的初始化

看启动文件（startup_stm32f407xx.s）中的关键代码：

```asm
/* 复制 .data 段从 Flash 到 RAM */
ldr r0, =_sdata     /* r0 = RAM 中 .data 段的起始地址 */
ldr r1, =_edata     /* r1 = RAM 中 .data 段的结束地址 */
ldr r2, =_sidata    /* r2 = Flash 中 .data 初始值的起始地址 */

LoopCopyDataInit:
    ldr r4, [r2, r3]   /* 从 Flash 读一个 32-bit 值 */
    str r4, [r0, r3]   /* 写到 RAM */
    adds r3, r3, #4     /* 地址偏移 +4 */
    adds r4, r0, r3     /* 检查是否到达结尾 */
    cmp r4, r1
    bcc LoopCopyDataInit /* 没到就继续 */
```

**这段代码的逻辑**：

```
_sdata  →  _edata   之间的 RAM 区域  ← 目标（要初始化的变量住在这）
_sidata →  ???      之间的 Flash 区域 ← 源（初始值存在这）
```

**如果 `_edata` 指向了错误的位置呢？**

```
正常情况：
  _sdata = 0x20000000
  _edata = 0x200003A0  （.data 段结束）
  → 复制 0x200003A0 - 0x20000000 = 928 字节 ✅

错误情况（本文的 bug）：
  _edata = 0x20000XXX  （.tdata 段的结束位置）
  → 复制范围过大，可能覆盖 .bss 段
  → 全局变量的初始值被错误的数据覆盖
```

### 3.2 _edata 定义在哪里

`_edata` 是在**链接器脚本（.ld 文件）** 中定义的。链接器脚本告诉链接器"把代码放这，把数据放那"，同时可以在特定位置定义符号。

```ld
.data : { ... } >RAM AT> FLASH

tdata : ALIGN(4)      /* 独立的 TLS 段 */
{
    ...
    _edata = .;        /* ← 错误！_edata 应该在 .data 段末尾，不是 .tdata 段末尾 */
}
```

**为什么这个 bug 难以发现？**
- 编译不报错（语法正确）
- 链接不报错（符号定义合法）
- 只有运行时才能看到效果（全局变量初始值错误）
- 而且效果很随机——取决于 `.tdata` 段是否存在、有多大

---

## 4. 知识深潜：链接器与静态库的"隐形规则"

### 4.1 静态库链接的核心规则

这是**嵌入式开发中最重要的链接器知识点之一**，没有之一。

**规则**：链接器从左到右扫描输入文件和库。

```
链接命令（简化版）：
  ld main.o libHal_Config.a libgcc.a libc.a

扫描过程：
  1. 遇到 main.o（目标文件）→ 全部链接进去
     → 记录 main.o 中的"未定义符号"：printf, HAL_Delay, ADC_IRQHandler...
     
  2. 遇到 libHal_Config.a（静态库）
     → 检查：main.o 需要哪些符号？
     → 从 libHal_Config.a 中找到能提供这些符号的 .o 文件
     → 只提取那些 .o 文件
     
  3. 遇到 libgcc.a → 同上
  4. 遇到 libc.a → 同上
```

**关键问题**：如果 `ADC_IRQHandler` 没有被任何代码"显式调用"，链接器就不会从静态库中提取包含它的 `.o` 文件。

### 4.2 为什么 ADC_IRQHandler "没被调用"？

```asm
/* 中断向量表（启动文件中） */
.word ADC_IRQHandler    /* 这是一个 .word（数据），不是函数调用 */
```

`.word ADC_IRQHandler` 在向量表里只是**存储了一个地址值**，链接器不把它当作"引用"（reference）。所以在链接器的眼里，`ADC_IRQHandler` 是"没人用"的符号。

**对比一下什么是"真正的引用"：**

```c
// 这是引用 → 链接器会去静态库里找 ADC_IRQHandler
void call_it(void) {
    ADC_IRQHandler();  // 函数调用 = 符号引用
}

// 这不是引用 → 链接器不会去找
void (*handler)(void) = ADC_IRQHandler;  // 赋值语句，但链接器可能认为是"运行时赋值"
```

### 4.3 怎么解决？三种方案

**方案 A：不要把中断处理函数放进静态库**

```cmake
# 直接编译 .c 文件（不用 ar 打包成 .a）
add_executable(bootloader
    startup_stm32f407xx.s
    syscalls.c          # 直接编译 → 强符号，必然链接
    stm32f4xx_it.c      # 直接编译 → ADC_IRQHandler 必然链接
)
```

**方案 B：在链接命令中强制提取（--whole-archive）**

```cmake
target_link_libraries(bootloader PRIVATE
    -Wl,--whole-archive
    Hal_Config_Lib      # 强制提取所有 .o
    -Wl,--no-whole-archive
)
```

**方案 C：在启动文件或 main.c 中引用它**

```c
// 强制链接器认为这个符号"被使用"了
extern void ADC_IRQHandler(void);
void *force_link = (void *)ADC_IRQHandler;
```

**我们用的方案 A**——最简单、最可靠。

---

## 5. 知识深潜：弱符号与中断向量表

### 5.1 什么是弱符号

在 ARM 的启动文件中，你会看到这样的代码：

```asm
        .weak   ADC_IRQHandler        ← 声明为弱符号
        .thumb_set ADC_IRQHandler, Default_Handler  ← 默认指向 Default_Handler
```

**弱符号的规则**：

```
强符号（目标文件中直接定义的函数）  >  弱符号（.weak 声明的）
```

如果有两个同名符号，一个是强的一个是弱的，链接器选择强的。

```
情况1：只有弱符号
  ADC_IRQHandler → Default_Handler（死循环）  ← 不好的情况

情况2：有强符号
  stm32f4xx_it.c 里定义了 ADC_IRQHandler()  → 强符号
  启动文件里的 ADC_IRQHandler                → 弱符号
  → 链接器选择强符号 ✅
  
情况3：强符号在 .a 中但没被提取
  stm32f4xx_it.c 在 Hal_Config_Lib.a 中
  → 链接器没有提取这个 .o（因为"没人调用"ADC_IRQHandler）
  → 只剩下弱符号
  → 程序用的是 Default_Handler ❌ ← 本文的问题！
```

### 5.2 怎么判断符号是强还是弱

```bash
arm-none-eabi-nm bootloader.elf | grep ADC_IRQHandler
```

输出：
```
08000590 W ADC_IRQHandler    ← W = Weak（弱符号）← 出问题了！
```

如果链接正确：
```
08000590 T ADC_IRQHandler    ← T = Text 段（强符号）← 正常
```

**`nm` 命令输出的符号类型：**

| 字母 | 含义 | 说明 |
|------|------|------|
| `T` / `t` | Text 段 | 代码，大写=全局，小写=局部 |
| `D` / `d` | Data 段 | 已初始化数据 |
| `B` / `b` | BSS 段 | 未初始化数据 |
| `W` | Weak | 弱符号 |
| `U` | Undefined | 未定义（在其他地方定义） |
| `A` | Absolute | 绝对地址 |

---

## 6. 知识深潜：printf 的内部世界

### 6.1 printf("TEST\r\n") 为什么会死机

`printf` 不是简单地把字符发到串口。它内部做了很多事情：

```
printf("TEST\r\n")
  │
  ├─ 1. 解析格式字符串（这里没有 %，所以比较简单）
  │
  ├─ 2. 需要 buffer 来格式化输出
  │   → 调用 malloc(size)
  │
  ├─ 3. malloc 调用 _sbrk(incr)
  │   → _sbrk 向操作系统申请更多内存（扩展堆）
  │   → 在嵌入式系统中，_sbrk 由开发者自己实现
  │
  ├─ 4. 如果 _sbrk 返回 -1（失败）
  │   → malloc 返回 NULL
  │   → printf 走错误路径
  │   → 可能调用 abort() 或产生未定义行为
  │   → 触发异常
  │   → 进入某个中断处理函数
  │   → 如果这个中断处理函数是弱符号（Default_Handler）→ 死循环！
  │
  └─ 5. 如果成功
      → 格式化 "TEST\r\n"
      → 调用 __io_putchar 逐字符输出
```

### 6.2 _sbrk 是什么

在嵌入式系统中，没有操作系统帮你管理内存。`malloc` 需要知道"堆"在哪里、有多大。这个信息由 `_sbrk` 函数提供。

```c
// syscalls.c 中的典型实现
caddr_t _sbrk(int incr) {
    extern char _end;          // 链接器定义的：.bss 段结束位置
    static char *heap_end = 0;
    char *prev_heap_end;

    if (heap_end == 0) {
        heap_end = &_end;      // 堆从 .bss 段末尾开始
    }
    prev_heap_end = heap_end;
    
    // 检查堆是否会超出栈的边界
    if (heap_end + incr > stack_ptr) {
        errno = ENOMEM;
        return (caddr_t)-1;    // ← 内存不足！
    }
    
    heap_end += incr;
    return (caddr_t)prev_heap_end;
}
```

### 6.3 两个 _sbrk 的问题

如果项目中有两个文件都定义了 `_sbrk`：

```c
// syscalls.c
caddr_t _sbrk(int incr) { ... }

// sysmem.c（另一个实现）
void *_sbrk(ptrdiff_t incr) { ... }
```

加上 `--allow-multiple-definition`，链接器不会报错，但**随机选择一个**。

如果选到了行为错误的那个：
- 堆扩展可能返回错误地址
- `malloc` 返回的内存可能是无效的
- `printf` 使用无效内存 → 崩溃

**教训**：永远不要用 `--allow-multiple-definition`，它掩盖的是真正的问题。

---

## 7. 调试方法论：一步步缩小范围的思路

### 7.1 死机排查的通用流程

```
┌─────────────────────────────────────────────────────┐
│  第1步：确定死机位置                                  │
│  → 读取 PC 值                                       │
│  → 用 objdump 反汇编查看 PC 对应的函数               │
│  → 确定是死循环（b.n self）还是 HardFault            │
├─────────────────────────────────────────────────────┤
│  第2步：如果是死循环，查符号类型                       │
│  → arm-none-eabi-nm elf | grep 函数名               │
│  → W（弱符号）= 链接问题，强符号没被拉进来            │
│  → T（强符号）= 代码逻辑问题                         │
├─────────────────────────────────────────────────────┤
│  第3步：如果是弱符号问题                              │
│  → 检查这个符号的定义在 .o 还是 .a 中               │
│  → 如果在 .a 中 → 为什么没被提取？                   │
│    → 没有代码引用它？→ 方案A: 直接编译 .c           │
│    → 链接顺序不对？→ 调整链接顺序                    │
│    → 需要强制提取？→ --whole-archive                │
├─────────────────────────────────────────────────────┤
│  第4步：检查启动代码初始化                           │
│  → _edata / _sidata 是否正确？                      │
│  → .data 段复制范围是否正确？                        │
│  → 检查链接脚本中符号定义的位置                      │
├─────────────────────────────────────────────────────┤
│  第5步：检查标准库相关                               │
│  → _sbrk 是否有且只有一个定义？                      │
│  → 有没有 --allow-multiple-definition？             │
│  → __io_putchar 是否实现？                          │
└─────────────────────────────────────────────────────┘
```

### 7.2 本案例的完整推理链

```
现象: printf 死机
  ↓
排查: HAL_UART_Transmit 正常 → 串口硬件没问题
  ↓
排查: printf 内部调用 malloc → malloc 调用 _sbrk
  ↓
排查: 可能有两个 _sbrk 定义 → --allow-multiple-definition 导致随机选择
  ↓
排查: 但 printf 死机不一定只是 _sbrk 的问题
  ↓
关键发现: PC = 0x08000590 = ADC_IRQHandler = 死循环（Default_Handler）
  ↓
问题: 为什么 ADC_IRQHandler 用的是弱符号而不是强符号？
  ↓
原因: stm32f4xx_it.c 在 Hal_Config_Lib.a 静态库中
  ↓
原因: 链接器不认为 ADC_IRQHandler 被"引用"（只在向量表中有地址）
  ↓
原因: 链接器没有从静态库中提取 stm32f4xx_it.o
  ↓
修复: 将 stm32f4xx_it.c 和 syscalls.c 从静态库移到直接编译
  ↓
验证: arm-none-eabi-nm | grep ADC_IRQHandler → T（强符号）✅
```

---

## 8. 工具箱：你应该记住的命令

### 8.1 查看符号表

```bash
# 查看所有符号
arm-none-eabi-nm bootloader.elf

# 过滤特定符号
arm-none-eabi-nm bootloader.elf | grep ADC_IRQHandler

# 查看所有未定义符号（可能缺少的函数）
arm-none-eabi-nm bootloader.elf | grep " U "

# 查看所有弱符号（可能被覆盖的中断处理函数）
arm-none-eabi-nm bootloader.elf | grep " W "
```

### 8.2 反汇编

```bash
# 反汇编整个文件
arm-none-eabi-objdump -d bootloader.elf

# 查看特定地址附近的反汇编
arm-none-eabi-objdump -d bootloader.elf | grep -A10 "0800059"

# 反汇编特定函数
arm-none-eabi-objdump -d bootloader.elf | grep -A20 "<ADC_IRQHandler>:"
```

### 8.3 查看段信息

```bash
# 查看所有段（section）
arm-none-eabi-readelf -S bootloader.elf

# 查看 .data 段的详细信息
arm-none-eabi-readelf -x .data bootloader.elf
```

### 8.4 检查链接顺序

```bash
# 在 CMake 编译时查看实际的链接命令（开启 VERBOSE）
cmake --build build -- VERBOSE=1

# 或者
ninja -v
```

关注输出中的：
- 哪些是 `.o` 文件（直接编译）
- 哪些是 `.a` 文件（静态库）
- 静态库的顺序是什么
- 有没有 `--allow-multiple-definition`

---

## 9. 举一反三：这套知识还能用在哪

### 9.1 类似的问题场景

| 场景 | 症状 | 根本原因 | 用到的知识 |
|------|------|---------|-----------|
| 外设中断不响应 | 中断触发了但程序没反应 | 中断处理函数在 `.a` 中没被提取 | 静态库链接规则 |
| FreeRTOS 定时器不工作 | SysTick_Handler 没有被调用 | 同上 | 同上 |
| 全局变量初始值不对 | 变量值是随机数而不是初始化的值 | `_edata` 定义错误或 `.data` 复制失败 | 启动代码初始化 |
| malloc 返回 NULL | 动态分配失败 | `_sbrk` 实现有误或堆空间被栈覆盖 | `_sbrk` 机制 |
| OTA 升级后程序死机 | 新固件跑不起来 | 中断向量表没更新或 VTOR 没设置 | 中断向量表机制 |

### 9.2 设计原则：什么该放静态库，什么不该

| 应该放静态库（`.a`） | 不应该放静态库（直接编译） |
|---------------------|------------------------|
| HAL 库（如 stm32f4xx_hal.c） | 中断处理函数（`xxx_IRQHandler`） |
| 第三方库（如 lwip, fatfs） | 系统调用实现（`_sbrk`, `_write`） |
| 算法库（如 CMSIS-DSP） | 启动文件（`startup_stm32f407xx.s`） |
| 驱动库（只要不含 ISR） | 链接器脚本相关的符号定义文件 |

**核心原则**：如果某个函数**必须存在**（即使没有代码显式调用它），就不要把它放进静态库。中断处理函数、系统调用、启动代码都属于这类。

---

## 本文档对应的原始调试笔记

详见 [`01_Bootloader_死机调试笔记.md`](./01_Bootloader_死机调试笔记.md)。
