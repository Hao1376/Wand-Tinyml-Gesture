# STM32F407 HardFault 全链路调试实战指南

> **从零开始，手把手教你如何像侦探一样找到并消灭 HardFault**
>
> 本文档基于一个真实的 STM32F407 + TFLM（TensorFlow Lite Micro）项目调试案例。
> 我们从芯片一上电就死机开始，一步步追踪到最终根因，经历了 FPU 配置错误、
> C++ 全局对象构造函数丢失、链接器符号名不匹配三个层层递进的问题。
>
> 如果你是一个刚学完 GPIO/UART 外设驱动、刚接触 RTOS 和调试器的嵌入式学生，
> 这篇文档就是为你写的。

---

## 目录

1. [前置知识：你需要先了解什么](#1-前置知识你需要先了解什么)
2. [背景：我们的项目是什么样的](#2-背景我们的项目是什么样的)
3. [第一阶段：拿到一个 HardFault，该看什么](#3-第一阶段拿到一个-hardfault该看什么)
4. [第二阶段：CFSR 寄存器告诉我们什么](#4-第二阶段cfsr-寄存器告诉我们什么)
5. [第三阶段：修复 FPU，但新的 HardFault 来了](#5-第三阶段修复-fpu但新的-hardfault-来了)
6. [第四阶段：PC 飞到了 RAM 里，怎么办](#6-第四阶段pc-飞到了-ram-里怎么办)
7. [第五阶段：断点定位 + vptr = 0 的发现](#7-第五阶段断点定位--vptr--0-的发现)
8. [第六阶段：map 文件追踪 —— .init_array 去哪了](#8-第六阶段map-文件追踪----init_array-去哪了)
9. [第七阶段：符号名不匹配的最后一击](#9-第七阶段符号名不匹配的最后一击)
10. [调试思路总结：一套可复用的方法论](#10-调试思路总结一套可复用的方法论)
11. [附录：Ozone 常用命令速查表](#11-附录ozone-常用命令速查表)
12. [附录：关键概念速查表](#12-附录关键概念速查表)

---

## 1. 前置知识：你需要先了解什么

在开始之前，你需要知道几个概念。不用完全理解，有个印象就行，后面会结合实际调试过程详细解释。

### 1.1 什么是 HardFault

想象你在写一本小说，写到一半突然停电了。HardFault 就像是 MCU 的"紧急停车"——当 CPU 遇到了它完全无法处理的错误（比如执行了不存在的指令、访问了不存在的内存地址），它就会触发 HardFault 中断，跳到一个叫做 `HardFault_Handler` 的函数里。

如果你没有在 `HardFault_Handler` 里写任何代码（或者写了一个死循环），CPU 就会永远停在那里。这就是你看到程序"死机"的原因。

### 1.2 几个关键寄存器

| 寄存器 | 全名 | 用人话说 |
|--------|------|----------|
| **PC** | Program Counter | CPU 当前正在执行哪条指令的地址 |
| **SP** | Stack Pointer | 栈指针——CPU 用来临时存数据的一块内存的"游标" |
| **LR** | Link Register | 函数返回地址——执行完当前函数后回到哪里 |
| **CFSR** | Configurable Fault Status Register | "到底出了什么错"的详细报告 |

### 1.3 什么是调试器

调试器（我们用的是 SEGGER Ozone）就像是你给 MCU 装的一个"透视镜"。它可以：
- 暂停 CPU 执行（halt）
- 查看所有寄存器的值
- 逐行执行代码（step）
- 在某个地址设断点（breakpoint）
- 直接读写 MCU 的内存

### 1.4 Flash 和 RAM 的区别

| | Flash | RAM |
|--|-------|-----|
| **类比** | 硬盘 | 内存 |
| **掉电后** | 数据还在 | 数据消失 |
| **用途** | 存程序代码、常量数据 | 存变量、栈、堆 |
| **STM32 地址** | `0x08000000` 起 | `0x20000000` 起 |
| **能执行代码** | 能 | 能，但不应该（除非你把代码复制到 RAM 再执行）|

---

## 2. 背景：我们的项目是什么样的

### 2.1 硬件

- **MCU**: STM32F407VET6
  - 512KB Flash（存程序的地方）
  - 128KB RAM（运行时存变量的地方）
  - ARM Cortex-M4 内核，带硬件浮点单元（FPU）
- **传感器**: MPU6050（六轴加速度计+陀螺仪）
- **调试器**: SEGGER J-Link + Ozone 软件

### 2.2 软件架构

```
FreeRTOS（实时操作系统）
  ├── 传感器采集任务（读 MPU6050）
  ├── 手势识别任务（调用 TFLM AI 推理）
  └── 其他任务...
```

我们在 STM32 上跑 TensorFlow Lite Micro（TFLM），做一个手势识别的 AI 应用。

### 2.3 Flash 分区布局（内存地图）

STM32F407 的 512KB Flash 被我们划分成了好几个区域：

```
地址范围              名称        大小    用途
0x08000000~0x08007FFF BOOTLOADER  32KB   引导程序（出厂固件）
0x08008000~0x0800BFFF METADATA    16KB   固件元数据
0x0800C000~0x0800FFFF UNUSED_ONE  16KB   保留
0x08010000~0x0801FFFF WEIGHTS     64KB   AI 模型权重（TensorFlow 模型文件）
0x08020000~0x0803FFFF FLASH(APP)  128KB  我们的应用程序代码 ← 0x08020000
0x08040000~0x0805FFFF APP_BACKUP  128KB  备份分区
0x08060000~0x0807FFFF TFLM_FRAME  128KB  TFLM 框架代码 ← 0x08060000
```

**关键点**：我们的 APP 代码从 `0x08020000` 开始（不是 `0x08000000`），TFLM 框架在 `0x08060000`。这意味着 CPU 执行到 AI 相关代码时，需要"跨区"跳转。

---

## 3. 第一阶段：拿到一个 HardFault，该看什么

### 3.1 现象

烧录固件后，程序一启动就死了。Ozone 显示停在了 `HardFault_Handler`。

### 3.2 第一步：写一个能"说话"的 HardFault_Handler

默认的 `HardFault_Handler` 通常是这样的：

```c
void HardFault_Handler(void) {
    while (1) {
        // 永远卡在这里
    }
}
```

这等于什么都没说。你需要让它把"死因"记录下来。我们把它改成了这样：

```c
void HardFault_Handler(void) {
    volatile uint32_t cfsr     = SCB->CFSR;     // 故障状态寄存器
    volatile uint32_t hfsr     = SCB->HFSR;     // HardFault 状态
    volatile uint32_t mmfar    = SCB->MMFAR;    // 内存管理故障地址
    volatile uint32_t bfar     = SCB->BFAR;     // 总线故障地址
    volatile uint32_t fault_pc = 0;             // 出错时正在执行的指令
    volatile uint32_t fault_lr = 0;             // 出错时的返回地址

    // 从栈中读取出错时的 PC 和 LR（后续会详细解释这段代码）
    __asm volatile (
        "TST LR, #4 \n"          // 判断是 MSP 还是 PSP
        "ITE EQ \n"
        "MRSEQ %0, MSP \n"       // 如果是 MSP
        "MRSNE %0, PSP \n"       // 如果是 PSP
        : "=r" (fault_pc)
    );

    fault_lr  = ((uint32_t *)__get_MSP())[5];  // LR 在栈帧中的位置
    fault_pc = ((uint32_t *)__get_MSP())[6];    // PC 在栈帧中的位置

    __BKPT(0);  // 触发断点，让调试器停在这里
    while (1);
}
```

**`__BKPT(0)` 是什么？** 这是一条 ARM 汇编指令，意思是"在这里打断点"。当程序执行到这条指令时，调试器（Ozone）会自动暂停，你就能查看所有寄存器的值了。

### 3.3 第二步：看 CFSR 寄存器

程序停在 `__BKPT(0)` 后，在 Ozone 的 Variables 窗口（或 Watch 窗口）里查看 `cfsr` 的值。

**我们第一次看到的是：`cfsr = 0x00000100`**

这个十六进制数怎么解读？CFSR 由好几个子寄存器组成，我们只关心 bit8：

```
bit 8: NOCP (No Coprocessor) = 1
```

**NOCP 是什么意思？** Cortex-M4 有一个可选的浮点运算单元（FPU，也叫协处理器）。NOCP = 1 表示 **CPU 尝试执行了浮点指令，但 FPU 没有被启用**。

就像你买了一辆车，发动机是选配的，但你没装发动机就踩油门——CPU 执行浮点指令时发现 FPU 不存在，立刻报错。

---

## 4. 第二阶段：CFSR 寄存器告诉我们什么

### 4.1 CFSR 寄存器的结构

CFSR（Configurable Fault Status Register）是 ARM Cortex-M 的"故障报告单"。它是一个 32 位寄存器，分成三个部分：

```
CFSR (32 bits)
├── UFSR (Usage Fault Status Register)  bits [15:0]  —— "用法错误"
│   ├── bit 0: UNDEFINSTR  - 执行了未定义指令
│   ├── bit 1: INVSTATE    - 无效的状态（ARM/Thumb 混淆）
│   ├── bit 2: INVPC       - 无效的 PC 加载
│   ├── bit 3: NOCP        - 协处理器不存在（FPU 未启用！）
│   ├── bit 8: UNALIGNED   - 非对齐访问
│   └── ...
├── BFSR (Bus Fault Status Register)    bits [23:16] —— "总线错误"
│   └── 访问了不存在的内存地址
└── MMFSR (Memory Management Fault)     bits [31:24] —— "内存管理错误"
    └── MPU 违规等
```

**记住这几个常用的：**

| CFSR 值 | 含义 | 人话 |
|---------|------|------|
| `0x00000100` | bit8 = NOCP | FPU 没开就用了浮点运算 |
| `0x00000001` | bit0 = UNDEFINSTR | 执行了不存在的指令（可能是 PC 跑飞了） |
| `0x00000200` | bit9 = INVSTATE | Thumb/ARM 模式混淆 |
| `0x00000201` | bit0+bit9 | PC 跑到了数据区，把数据当指令执行了 |

### 4.2 修复 FPU

FPU 没启用，那我们就启用它。FPU 的启用在 `SystemInit()` 函数里（芯片上电后第一个被调用的初始化函数）：

```c
void SystemInit(void) {
    /* 启用 FPU */
    SCB->CPACR |= ((3UL << 10*2) | (3UL << 11*2));  // bits 20-23 = 0b11, 0b11

    /* 设置中断向量表偏移 */
    SCB->VTOR = 0x08020000;  // 我们的 APP 从 0x08020000 开始
}
```

`SCB->CPACR` 的 bits [20:23] 控制是否允许访问 CP10 和 CP11（就是 FPU）。写入 `0b11` 表示"完全访问"。

同时还要确保 FreeRTOS 配置里开启了 FPU：

```c
// FreeRTOSConfig.h
#define configENABLE_FPU  1   // 之前是 0！改成 1
```

**修复后重新编译烧录** —— NOCP 错误消失了！

### 4.3 小结

这一阶段很简单：看 CFSR → 发现 NOCP → 启用 FPU → 搞定。

但现实不会这么简单。FPU 修复后，程序还是死机了，只是 CFSR 变了。

---

## 5. 第三阶段：修复 FPU，但新的 HardFault 来了

### 5.1 新的 CFSR

修复 FPU 后重新跑，这次 `cfsr` 变成了：

```
UFSR = 0x00200000
bit 21 = INVSTATE
```

**INVSTATE 是什么？** Cortex-M 有两种指令集模式：
- **Thumb 模式**：16 位/32 位混合指令，Cortex-M 默认和唯一支持的执行模式
- **ARM 模式**：32 位指令，Cortex-M **不支持**

INVSTATE 表示 CPU 进入了无效的执行状态。通常是因为 **PC 跑到了不该去的地方**。

### 5.2 关键线索：fault_pc 在 RAM 里

查看 HardFault_Handler 记录的 `fault_pc`：

```
fault_pc = 0x2001FAB0
```

**`0x2001FAB0` 开头是 `0x2`，这是 RAM 地址！**（`0x2` 开头 = RAM，`0x08` 开头 = Flash）

CPU 去执行 RAM 里的数据了！RAM 里存的是变量、栈数据，不是代码。CPU 把一堆"垃圾数据"当成指令来执行，当然会 INVSTATE。

**这说明 PC 跑飞了——程序的控制流被破坏了。**

### 5.3 这时候该怎么办？

PC 跑飞有两个可能的原因：
1. **某个函数返回地址被破坏了**：函数调用用栈来保存返回地址，如果栈被写坏了，函数返回时就会跳到随机地址
2. **某个函数指针是错的**：C/C++ 的虚函数调用、回调函数都是通过函数指针跳转的。如果函数指针是错的，就会跳飞

我们暂时不确定是哪种，需要进一步排查。

---

## 6. 第四阶段：PC 飞到了 RAM 里，怎么办

### 6.1 策略：在 main() 设断点

既然 PC 跑飞了，我们需要知道程序跑到哪里才飞的。最简单的方法：**在 `main()` 函数入口设断点**，看能不能跑到 `main()`。

在 Ozone 里的操作：
1. 下载 ELF 文件
2. 在代码窗口找到 `main()` 函数，双击行号设断点（或者右键 → Set Breakpoint）
3. 点击 Go 运行

**断点命中了！** PC 停在了 `main()` 的第一行。

**这说明什么？** 说明从上电到 `main()` 之前的所有初始化都成功了：
- `Reset_Handler`（复位处理）✓
- `SystemInit()`（时钟/FPU 初始化）✓
- `.data` 段复制（从 Flash 到 RAM）✓
- `.bss` 段清零 ✅
- `__libc_init_array`（C++ 全局构造函数）✅ ...等等，真的成功了吗？先打个问号
- `main()` 入口 ✓

### 6.2 从 main() 开始，一步一步走

从 `main()` 的代码看，初始化流程是一堆外设初始化：

```c
int main(void) {
    FLASH->ACR = ...;          // Flash 等待周期配置
    HAL_Init();
    SystemClock_Config();      // 系统时钟配置
    HAL_MPU_Disable();
    platform_keys_init();      // 按键初始化
    platform_uart_init();      // 串口初始化
    platform_leds_init();      // LED 初始化
    MPU6050_Init();            // 加速度计初始化
    EKF_Init();                // 姿态解算初始化
    SEGGER_RTT_Init();         // 调试输出初始化
    RTOS_Init();               // FreeRTOS 初始化
    SEGGER_SYSVIEW_Conf();     // 系统监控配置
    App_UART_BootTrigger_Init();
    GestureInference_Init();    // ← 最可疑！AI 推理初始化
    vTaskStartScheduler();     // 启动 FreeRTOS 调度器
}
```

**`GestureInference_Init()` 是最可疑的**，因为它是唯一一个涉及 TFLM 框架和 C++ 虚函数调用的初始化函数。

### 6.3 策略：在可疑函数前后设断点

不用从 `main()` 一行一行 F10 走（太慢了），直接在 `GestureInference_Init()` 之前和之后设断点。

如果 `GestureInference_Init()` 之前的断点能命中，之后的断点不能命中——那崩就在这个函数里。

果然！**程序在 `GestureInference_Init()` 内部崩了。**

---

## 7. 第五阶段：断点定位 + vptr = 0 的发现

### 7.1 在 AddBuiltin 内部设断点

`GestureInference_Init()` 的代码如下：

```c
static tflite::MicroMutableOpResolver<8> s_resolver;  // 全局 C++ 对象

int GestureInference_Init(void) {
    // ... 加载模型 ...

    s_resolver.AddConv2D();       // 注册卷积算子
    s_resolver.AddMaxPool2D();    // 注册最大池化算子
    s_resolver.AddMean();         // 注册均值算子
    // ...
}
```

在 Ozone 反汇编窗口中，`AddBuiltin` 函数（被 `AddConv2D` 内部调用）的代码是这样的：

```asm
; AddBuiltin 入口地址: 0x08072DC0（在 TFLM_FRAME 区）
08072DC0  PUSH.W  {R3-R9, LR}
08072DC4  CMP     R1, #32
08072DC6  BEQ     0x08072E26
08072DC8  MOV     R4, R0
08072DCA  MOV     R5, R1
08072DCC  MOV     R8, R2
08072DCE  MOV     R9, R3
08072DD0  LDR     R3, [R0]      ; ← 关键指令！
08072DD2  LDR     R3, [R3]      ; ← 关键指令！
08072DD4  BLX     R3            ; ← 崩溃！
```

**让我解释这段汇编在干什么：**

这是 C++ 虚函数调用的标准流程：

```
LDR R3, [R0]      ; R0 指向 s_resolver 对象，[R0] 读出对象的第一个成员 → vptr（虚函数表指针）
LDR R3, [R3]      ; 用 vptr 去读虚函数表的第一个条目 → 实际的函数地址
BLX R3            ; 跳转到那个函数
```

**打个比方**：`s_resolver` 是一本通讯录。`[R0]` 打开通讯录第一页，上面写着"函数索引在第几页"。`[R3]` 翻到那一页，找到具体电话号码。`BLX R3` 打那个电话。

**如果 vptr 是 0（通讯录第一页是空的），那 `LDR R3, [R3]` 就会尝试读取地址 0 的内容——直接 HardFault！**

### 7.2 Ozone Step Into 的坑

我们在调试时尝试了 Step Into（F11）进入 `AddBuiltin`，结果 Ozone 显示 PC 跳到了 `0x2001FC00`（RAM 栈区）。

**这是一个坑！** Ozone 在跨 Flash bank（从 `0x0802xxxx` APP 区跳到 `0x0807xxxx` TFLM_FRAME 区）时，Step Into 可能显示错误的 PC 地址。实际 CPU 并没有跑到 RAM。

**教训：当 Step Into 显示的地址不合理时，用断点代替！**

```
; Ozone Command 窗口输入：
break.Set 0x08072DC0
```

然后用 Go 运行。断点命中了 `0x08072DC0`！**证明跳转是正确的。**

### 7.3 读 s_resolver 的 vptr

在断点停住后，我们在 Ozone Command 窗口读取 `s_resolver` 的内存：

```
; s_resolver 在 RAM 中的地址是 0x2000A1D8
r4 0x2000A1D8 4
```

结果：
```
0x2000A1D8: 00000000  00000000  00000000  00000000
```

**vptr = 0x00000000！全是零！**

这就是铁证——`s_resolver` 的虚函数表指针没有被初始化。一个 C++ 对象的 vptr 应该在构造函数里被设置成指向正确的虚函数表（在 Flash 中的某个地址），但现在它是 0。

### 7.4 为什么 vptr 是 0？

`s_resolver` 是一个 **全局静态 C++ 对象**：

```c
static tflite::MicroMutableOpResolver<8> s_resolver;
```

全局 C++ 对象的构造函数不是由你手动调用的，而是由 C/C++ 运行时在 `main()` 之前自动调用的。这个过程叫做 **C++ 全局构造**。

**整个启动流程是这样的：**

```
上电 → Reset_Handler
         ├── 1. 设置 SP（栈指针）
         ├── 2. 调用 SystemInit()（初始化时钟、FPU）
         ├── 3. 复制 .data 段（从 Flash 到 RAM）
         ├── 4. 清零 .bss 段
         ├── 5. 调用 __libc_init_array()  ← C++ 全局构造在这里！
         └── 6. 调用 main()
```

`__libc_init_array()` 会遍历一个叫做 `.init_array` 的特殊段，里面存着一组函数指针——每个函数指针对应一个全局对象的构造函数。它会依次调用这些函数。

**如果 `.init_array` 段是空的或者不存在，`s_resolver` 的构造函数就不会被调用，vptr 就一直是 0（.bss 清零的值）。**

---

## 8. 第六阶段：map 文件追踪 —— .init_array 去哪了

### 8.1 什么是 .map 文件

每次编译链接后，链接器会生成一个 `.map` 文件。这个文件记录了**每一个函数、每一个变量、每一段代码/数据在内存中的确切地址**。

它是调试时的"地图"——你想知道某个东西在哪，查 map 文件就对了。

### 8.2 在 map 文件中搜索 .init_array

我们打开 `wand.map` 文件，搜索 `init_array`：

```
; 在 "Discarded input sections" 区域里找到了：
.init_array    0x00000000  0x4  libtflmicro.a(AI_process.cc.obj)   ← 被丢弃了！
```

**`Discarded`！** 这个条目被丢弃了！地址 `0x00000000` 不是一个有效的地址——它说明链接器没有把这个 section 放到任何输出段里。

### 8.3 为什么会被丢弃

这要从链接器脚本（Linker Script，`.ld` 文件）说起。

链接器脚本告诉链接器："把代码放这里、把数据放那里"。如果链接器脚本里没有提到某个 section，链接器就不知道该把它放哪里，就会把它丢弃。

我们的链接器脚本里有 `.text`（代码段）、`.rodata`（只读数据段）、`.data`（初始化数据段）、`.bss`（未初始化数据段）……**但是没有 `.init_array`！**

```ld
; 当时的链接器脚本（简化版）：
SECTIONS
{
  .isr_vector { ... } > FLASH     /* 中断向量表 */
  .text       { ... } > FLASH     /* 代码 */
  .rodata     { ... } > FLASH     /* 只读数据 */
  .data       { ... } > RAM       /* 初始化数据 */
  .bss        { ... } > RAM       /* 未初始化数据 */
  /* ← 没有 .init_array！ */
}
```

### 8.4 修复：添加 .init_array 段

在链接器脚本的 `.text` 段后面加上 `.init_array`：

```ld
/* 在 .text 段之后添加 */
.init_array :
{
  . = ALIGN(4);
  _sinit = .;                        /* 起始地址标记 */
  KEEP(*(.init_array))               /* 保留所有 .init_array 条目 */
  KEEP(*(SORT(.init_array.*)))       /* 保留排序后的 .init_array.* 条目 */
  . = ALIGN(4);
  _einit = .;                        /* 结束地址标记 */
} > FLASH
```

**`KEEP()` 是什么？** 链接器默认会丢弃"没有被代码引用"的段（因为链接器觉得它们没用）。`.init_array` 就是这种——没有代码直接引用它，但它必须存在。`KEEP()` 告诉链接器："不管有没有被引用，都给我留着！"

### 8.5 重新编译验证

重新编译后，在 map 文件中搜索 `init_array`：

```
; 这次在输出段里找到了！
.init_array     0x0802BA64  0x8
  [0x0802BA64]  crtbegin.o 的 .init_array
  [0x0802BA68]  AI_process.cc.obj 的 .init_array  ← s_resolver 的构造函数！
_sinit = 0x0802BA64
_einit = 0x0802BA6C
```

**`.init_array` 确实链接进去了！** 里面有两个构造函数指针，第二个就是 `AI_process.cc` 的——负责初始化 `s_resolver`。

用 `arm-none-eabi-objdump` 查看 `.init_array` 的内容：

```bash
arm-none-eabi-objdump -s -j .init_array wand.elf
```

```
Contents of section .init_array:
 802ba64 390e0208 752e0708
```

解析这两个函数指针（little-endian）：
- `0x08020E39` — CRT 初始化函数
- `0x08072E75` — `s_resolver` 的构造函数包装 `_GLOBAL__sub_I_GestureInference_Init`

都在 Flash 地址范围里，看起来正确。

**但烧录后……vptr 还是 0！** 😱

---

## 9. 第七阶段：符号名不匹配的最后一击

### 9.1 问题定位：__libc_init_array 没有被正确执行

Flash 里的 `.init_array` 内容是对的，但 `s_resolver` 的 vptr 还是 0。说明 **`__libc_init_array()` 函数虽然被调用了，但它没有遍历到正确的地址范围**。

### 9.2 __libc_init_array 的工作原理

`__libc_init_array` 是 GCC 提供的标准函数（在 `crt0.o` 里），它的 C 语言等价实现大致是这样的：

```c
extern void (*__init_array_start[])(void);
extern void (*__init_array_end[])(void);

void __libc_init_array(void) {
    // 遍历 __init_array_start 到 __init_array_end 之间的所有函数指针
    for (void (**fn)(void) = __init_array_start; fn < __init_array_end; fn++) {
        (*fn)();  // 调用每个构造函数
    }
}
```

**关键：它用的符号名是 `__init_array_start` 和 `__init_array_end`！**

但我们的链接器脚本里定义的符号名是：

```ld
_sinit = .;   /* 我们用的名字 */
_einit = .;   /* 我们用的名字 */
```

**`_sinit` ≠ `__init_array_start`！**

### 9.3 验证：用 nm 工具查看符号

```bash
arm-none-eabi-nm wand.elf | findstr init_array
```

```
0802ba64 d __frame_dummy_init_array_entry    ← .init_array 的起始地址，对
08029b88 T __libc_init_array                  ← 函数地址，对
```

**`__init_array_start` 和 `__init_array_end` 不存在！**

那 `__libc_init_array` 里的 `extern __init_array_start` 会解析成什么？**0！**（未定义的符号默认解析为 0）

所以 `__libc_init_array` 的 for 循环变成了：

```c
for (fn = 0; fn < 0; fn++) {   // 0 < 0 永远为 false
    (*fn)();                     // 永远不会执行！
}
```

**什么都没干就返回了！** 构造函数当然没被调用。

### 9.4 修复：使用正确的符号名

```ld
/* 修改前的（错误）： */
_sinit = .;
KEEP(*(.init_array))
KEEP(*(SORT(.init_array.*)))
_einit = .;

/* 修改后的（正确）： */
PROVIDE(__init_array_start = .);
KEEP(*(.init_array))
KEEP(*(SORT(.init_array.*)))
PROVIDE(__init_array_end = .);
```

**`PROVIDE` 是什么？** `PROVIDE` 意思是"定义这个符号，但如果其他地方已经定义了就不覆盖"。用 `PROVIDE` 比 `=` 更安全——万一某个库已经定义了同名符号，不会冲突。

### 9.5 验证修复

重新编译后：

```bash
arm-none-eabi-nm wand.elf | findstr init_array
```

```
0802ba64 d __frame_dummy_init_array_entry
0802ba64 d __init_array_start    ← 现在有了！
0802ba6c d __init_array_end      ← 现在有了！
08029b88 T __libc_init_array
```

烧录后……**vptr = 0x0807xxxx，不再是 0 了！程序成功启动！** 🎉

---

## 10. 调试思路总结：一套可复用的方法论

### 10.1 HardFault 调试五步法

```
┌─────────────────────────────────────────────────────┐
│  第1步：让 HardFault_Handler "说话"                  │
│  → 记录 CFSR、PC、LR 等关键寄存器                     │
│  → 用 __BKPT(0) 让调试器自动停住                     │
├─────────────────────────────────────────────────────┤
│  第2步：读 CFSR，确定故障类型                        │
│  → NOCP？→ FPU 问题                                │
│  → INVSTATE/UNDEFINSTR？→ PC 跑飞了                │
│  → PRECERR/IBUSERR？→ 访问了无效地址               │
├─────────────────────────────────────────────────────┤
│  第3步：看 fault_pc，判断在哪里崩的                  │
│  → 在 Flash 中？→ 对应具体函数                      │
│  → 在 RAM 中？→ PC 被破坏了                         │
│  → 在 0x00000000？→ 函数指针是 NULL                 │
├─────────────────────────────────────────────────────┤
│  第4步：用断点二分法缩小范围                         │
│  → main() 能不能到？                               │
│  → 在可疑函数前后设断点                              │
│  → 不用 Step Into/Over（可能有显示 bug），用断点    │
├─────────────────────────────────────────────────────┤
│  第5步：查看 map 文件，确认链接地址                  │
│  → 函数/变量实际在什么地址？                        │
│  → section 有没有被 Discard？                       │
│  → 符号名是否匹配？                                │
└─────────────────────────────────────────────────────┘
```

### 10.2 常见 HardFault 原因速查

| 现象 | 可能原因 | 排查方法 |
|------|---------|---------|
| CFSR = NOCP | FPU 未启用 | 检查 SCB->CPACR 和 configENABLE_FPU |
| fault_pc 在 RAM | 栈溢出/函数指针错误 | 检查栈大小、C++ 虚函数指针 |
| fault_pc = 0 | NULL 函数指针调用 | 检查回调/虚函数有没有初始化 |
| fault_pc 在无效 Flash | PC 跑飞 | 往上追溯调用链，找是谁破坏了 PC |
| CFSR = PRECERR | 访问了不存在的地址 | 检查指针、数组越界、外设地址 |
| 只在特定条件下崩 | 竞态/时序问题 | 检查中断优先级、共享变量保护 |

### 10.3 C++ 在嵌入式中的特殊注意事项

如果你在 STM32 上用 C++（特别是虚函数、全局对象），需要注意：

1. **全局对象的构造函数**：链接器脚本必须有 `.init_array` 段，且符号名必须是 `__init_array_start`/`__init_array_end`
2. **虚函数调用依赖 vptr**：vptr 在构造函数中设置，如果构造函数没被调用，vptr 就是 0
3. **异常处理（try/catch）**：嵌入式通常禁用（`-fno-exceptions`），因为需要额外内存
4. **RTTI（dynamic_cast/typeid）**：嵌入式通常禁用（`-fno-rtti`），因为需要类型信息表
5. **动态分配（new/delete）**：尽量避免，使用静态分配或内存池

### 10.4 链接器脚本（.ld）的必备 section 清单

一个完整的链接器脚本应该包含这些 section：

```ld
SECTIONS
{
  .isr_vector  { KEEP(*(.isr_vector)) }   > FLASH   /* 中断向量表 */
  .text        { *(.text .text*) }        > FLASH   /* 代码 */
  .init_array  { PROVIDE(__init_array_start = .);   /* C++ 构造函数 */
                 KEEP(*(.init_array));              /* ← 很多人会漏掉这个！*/
                 PROVIDE(__init_array_end = .); }   > FLASH
  .fini_array  { PROVIDE(__fini_array_start = .);
                 KEEP(*(.fini_array));
                 PROVIDE(__fini_array_end = .); }   > FLASH
  .rodata      { *(.rodata .rodata*) }    > FLASH   /* 只读数据 */
  .data        { *(.data .data*) }        > RAM     /* 初始化数据 */
  .bss         { *(.bss .bss*) }          > RAM     /* 未初始化数据 */
}
```

**最容易漏掉的就是 `.init_array` 和 `.fini_array`！** 如果你的项目里有 C++ 全局对象或者用到了 C++ 标准库，这两个 section 是必须的。

---

## 11. 附录：Ozone 常用命令速查表

SEGGER Ozone 的 Command 窗口（底部）支持这些命令：

| 命令 | 用途 | 示例 |
|------|------|------|
| `r4 地址 数量` | 读 32-bit 内存 | `r4 0x08020000 4` |
| `w4 地址 值` | 写 32-bit 内存/寄存器 | `w4 PC 0x08020DB1` |
| `r2 地址 数量` | 读 16-bit 内存 | `r2 0x20000000 8` |
| `w2 地址 值` | 写 16-bit 内存 | `w2 0x40020000 0x0084` |
| `break.Set 地址` | 设置断点 | `break.Set 0x08072DC0` |
| `break.Delete 地址` | 删除断点 | `break.Delete 0x08072DC0` |
| `exec go` | 运行 | `exec go` |
| `halt` | 暂停 | `halt` |
| `go` | 运行（简写） | `go` |

**常用快捷键：**

| 快捷键 | 功能 |
|--------|------|
| F5 | Go（运行） |
| F10 | Step Over（逐过程） |
| F11 | Step Into（逐语句） |
| Shift+F11 | Step Out（跳出） |
| F3 | Download（下载 ELF） |

**Ozone 调试注意事项：**
- `setpc` 不是 Ozone 命令，要用 `w4 PC 地址`
- Step Into 跨 Flash bank 时可能显示错误的 PC，用断点代替
- Download ELF 后 Ozone 会自动从 Reset_Handler 启动，不需要手动设置 PC

---

## 12. 附录：关键概念速查表

### ARM Cortex-M 内存映射

| 地址范围 | 区域 | 说明 |
|---------|------|------|
| `0x00000000~0x1FFFFFFF` | Code | 通常映射到 Flash（通过 VTOR 重映射）|
| `0x20000000~0x3FFFFFFF` | SRAM | RAM |
| `0x40000000~0x5FFFFFFF` | Peripheral | 外设寄存器 |
| `0xE0000000~0xE00FFFFF` | System | 系统寄存器（SCB、NVIC 等）|
| `0x08000000~0x0807FFFF` | Flash | STM32F407 的 512KB Flash |

### STM32F407 Flash Sector 大小

| Sector | 地址范围 | 大小 |
|--------|---------|------|
| 0 | `0x08000000~0x08003FFF` | 16KB |
| 1 | `0x08004000~0x08007FFF` | 16KB |
| 2 | `0x08008000~0x0800BFFF` | 16KB |
| 3 | `0x0800C000~0x0800FFFF` | 16KB |
| 4 | `0x08010000~0x0801FFFF` | 64KB |
| 5 | `0x08020000~0x0803FFFF` | 128KB |
| 6 | `0x08040000~0x0805FFFF` | 128KB |
| 7 | `0x08060000~0x0807FFFF` | 128KB |

### CFSR 位域定义

| 位 | 名称 | 含义 |
|----|------|------|
| 0 | UNDEFINSTR | 执行了未定义指令 |
| 1 | INVSTATE | 无效状态（ARM/Thumb）|
| 2 | INVPC | 无效 PC 加载 |
| 3 | NOCP | 协处理器不存在 |
| 7 | STKOF | 栈溢出 |
| 8 | UNALIGNED | 非对齐访问 |
| 9 | DIVBYZERO | 除以零 |
| 25 | PRECERR | 精确数据访问错误 |
| 26 | IBUSERR | 指令总线错误 |

### GCC 工具链常用命令

| 命令 | 用途 | 常用参数 |
|------|------|---------|
| `arm-none-eabi-nm` | 查看符号表 | `nm elf.elf` |
| `arm-none-eabi-objdump` | 反汇编/段内容 | `-d` 反汇编, `-s -j .section` 查段内容 |
| `arm-none-eabi-readelf` | 查看 ELF 结构 | `-S` 查看段, `-h` 查看头 |
| `arm-none-eabi-size` | 查看代码大小 | `size elf.elf` |

---

## 后记

这次调试的完整因果链：

```
根因：链接器脚本缺少 .init_array 段 + 符号名不匹配
  ↓
效果：C++ 全局对象 s_resolver 的构造函数没有被调用
  ↓
效果：s_resolver 的 vptr（虚函数表指针）= 0
  ↓
效果：AddBuiltin() 里 LDR R3, [R3] 读到地址 0
  ↓
效果：BLX R3 跳到地址 0（或附近无效地址）
  ↓
效果：CPU 尝试执行地址 0 处的"指令"
  ↓
现象：HardFault（INVSTATE / 执行了无效指令）
```

**中间还叠加了 FPU 未启用的问题（之前就存在的独立 bug），增加了排查的复杂度。**

调试的核心能力不是知道答案，而是**知道怎么一步步缩小问题的范围**。每次你排除一个可能性，就离真相更近一步。

希望这篇文档能帮到你。Happy Debugging! 🐛🔧
