# TFLM 物理隔离 - 深度技术解析

> 本文档深入剖析 TFLM 框架与 APP 物理隔离的完整实现细节，包括链接脚本、CMake 构建系统、跨区调用机制、权重分离等核心内容。
>
> **面试重点**：这个项目涉及链接脚本、内存布局、C/C++ 混合编程、静态库链接、ELF 文件格式等嵌入式核心知识。

---

## 目录

1. [整体架构概览](#1-整体架构概览)
2. [FLASH 内存布局详解](#2-flash-内存布局详解)
3. [链接脚本深度剖析](#3-链接脚本深度剖析)
4. [CMake 构建系统](#4-cmake-构建系统)
5. [跨区调用接口层](#5-跨区调用接口层)
6. [模型权重分离](#6-模型权重分离)
7. [ELF 文件与段结构](#7-elf-文件与段结构)
8. [关键技术问题解析](#8-关键技术问题解析)
9. [面试核心问题](#9-面试核心问题)
10. [调试与验证](#10-调试与验证)

---

## 1. 整体架构概览

### 1.1 系统分层架构

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                           应用层 (APP)                                       │
│  ┌─────────────────────────────────────────────────────────────────────┐   │
│  │  FreeRTOS 任务层                                                     │   │
│  │   - task_guster.c (手势任务)                                         │   │
│  │   - task_mpu6050.c (传感器采集)                                      │   │
│  │   - task_led.c / task_key.c (外设)                                  │   │
│  │                                                                      │   │
│  │  设备驱动层                                                           │   │
│  │   - MPU6050 (IMU 传感器)                                            │   │
│  │   - OLED (显示)                                                      │   │
│  │                                                                      │   │
│  │  算法层                                                               │   │
│  │   - EKF (扩展卡尔曼滤波，四元数融合)                                  │   │
│  └─────────────────────────────────────────────────────────────────────┘   │
│                                    │                                         │
│                                    │ extern "C" 调用                         │
│                                    ▼                                         │
│  ┌─────────────────────────────────────────────────────────────────────┐   │
│  │  AI 接口层 (AI_process.cc)                                            │   │
│  │   - GestureInference_Init()                                          │   │
│  │   - GestureInference_Run(frames, result)                            │   │
│  │   - GestureInference_LabelName(label)                               │   │
│  └─────────────────────────────────────────────────────────────────────┘   │
│                                    │                                         │
│                                    │ 调用 TFLM API                           │
│                                    ▼                                         │
├─────────────────────────────────────────────────────────────────────────────┤
│                        TFLM 框架层 (TFLM_FRAME)                              │
│  ┌─────────────────────────────────────────────────────────────────────┐   │
│  │  TensorFlow Lite Micro                                               │   │
│  │   - MicroInterpreter (推理调度)                                     │   │
│  │   - MicroMutableOpResolver (算子解析)                                 │   │
│  │   - Tensor Arena (张量内存池)                                        │   │
│  │                                                                      │   │
│  │  CMSIS-NN 算子库                                                      │   │
│  │   - Conv2D (卷积)                                                    │   │
│  │   - FullyConnected (全连接)                                          │   │
│  │   - MaxPool2D (池化)                                                 │   │
│  │   - Softmax (归一化指数)                                             │   │
│  │   - Quantize/Dequantize (量化/反量化)                                │   │
│  │   - Reshape (形状变换)                                               │   │
│  └─────────────────────────────────────────────────────────────────────┘   │
├─────────────────────────────────────────────────────────────────────────────┤
│                        模型权重层 (WEIGHTS)                                  │
│  ┌─────────────────────────────────────────────────────────────────────┐   │
│  │  手势识别 TFLite 模型 (~21KB INT8)                                   │   │
│  │   - 输入: (1, 100, 7) INT8  [100帧 x 7维 四元数+加速度]              │   │
│  │   - 输出: (1, 3) INT8  [circle, no_motion, sqa]                     │   │
│  └─────────────────────────────────────────────────────────────────────┘   │
├─────────────────────────────────────────────────────────────────────────────┤
│                        硬件层                                                │
│  ┌─────────────────────────────────────────────────────────────────────┐   │
│  │  STM32F407VET6                                                      │   │
│  │   - Cortex-M4 FPU                                                   │   │
│  │   - 512KB FLASH, 128KB+64KB RAM                                     │   │
│  │   - I2C, SPI, GPIO                                                  │   │
│  └─────────────────────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────────────────────┘
```

### 1.2 数据流

```
MPU6050 (IMU)                    TFLM_FRAME (0x08060000)          WEIGHTS (0x08010000)
     │                                   │                                  │
     ▼                                   │                                  │
┌─────────┐                        ┌──────────────┐                   ┌──────────────┐
│ 加速度  │ ──► EKF ──►           │              │                   │              │
│ 陀螺仪  │      四元数          │ GestureInf_  │ ◄── model.data ──► │ gesture_     │
│ (原始)  │                        │ Run()        │                   │ model_tflite │
└─────────┘                        │              │                   │   (~21KB)    │
                                   │  tflite::    │                   │              │
                                   │  MicroInterp  │                   │              │
                                   │  ::Invoke()   │                   │              │
                                   │              │                   │              │
                                   │ CMSIS-NN     │                   │              │
                                   │ Conv2D/FC    │                   │              │
                                   └──────────────┘                   └──────────────┘
                                         │
                                         ▼
                                   ┌──────────────┐
                                   │ GestureResult │
                                   │ label=circle │
                                   │ scores[3]   │
                                   └──────────────┘
                                         │
                                         ▼
                                   APP (0x08020000)
                                   task_guster.c
                                   显示到 OLED
```

### 1.3 编译产物分布

```
Memory region         Used Size  Region Size  %age Used
           FLASH:      119288 B       128 KB     91.01%  ← APP 代码
      TFLM_FRAME:       32428 B       128 KB     24.74%  ← TFLM 框架
         WEIGHTS:       21424 B        64 KB     32.69%  ← 模型权重
```

---

## 2. FLASH 内存布局详解

### 2.1 STM32F407 完整的内存映射

```
┌──────────────────────────────────────────────────────────────────────────────┐
│ 0x00000000 - 0xFFFFFFFF (4GB Address Space)                                 │
├──────────────────────────────────────────────────────────────────────────────┤
│                                                                              │
│  0xFFFFFFFF ┌─────────────────────────────────────────────────────────────┐ │
│             │ Vendor-specific (511MB)                                      │ │
│  0xE0100000 ├─────────────────────────────────────────────────────────────┤ │
│             │ Private Peripheral Bus (PPB) (1MB)                          │ │
│             │  - SCB (System Control Block)                                │ │
│             │  - SysTick                                                    │ │
│             │  - ETM (Embedded Trace)                                       │ │
│  0xE0000000 ├─────────────────────────────────────────────────────────────┤ │
│             │ Core Peripherals (1MB)                                       │ │
│             │  - NVIC (Nested Vector Interrupt Controller)                 │ │
│  0xE0000000 └─────────────────────────────────────────────────────────────┘ │
│                                                                              │
│  0x60000000 ┌─────────────────────────────────────────────────────────────┐ │
│             │ External Device (1GB)                                        │ │
│  0x40000000 ├─────────────────────────────────────────────────────────────┤ │
│             │ External RAM (1GB)                                           │ │
│  0x20000000 ├─────────────────────────────────────────────────────────────┤ │
│             │ SRAM (512MB)                                                  │ │
│             │                                                              │ │
│             │  ┌────────────────────────────────────────────────────────┐ │ │
│             │  │ 0x20020000 - 0x2003FFFF  │  SRAM2 (64KB, STM32F4独有)  │ │ │
│             │  ├────────────────────────────────────────────────────────┤ │ │
│             │  │ 0x2001FC00 - 0x2001FFFF  │  RESERVED (1KB)            │ │ │
│             │  │ 0x2001FC00               │  boot_magic 变量            │ │ │
│             │  ├────────────────────────────────────────────────────────┤ │ │
│             │  │ 0x20000000 - 0x2001FBFF  │  SRAM1 (127KB)              │ │ │
│             │  └────────────────────────────────────────────────────────┘ │ │
│  0x20000000 └─────────────────────────────────────────────────────────────┘ │
│                                                                              │
│  0x10000000 ┌─────────────────────────────────────────────────────────────┐ │
│             │ CCM RAM (64KB) - Core-Coupled Memory                        │ │
│             │  - CPU 核心独享，无 AHB 总线延迟                              │ │
│             │  - 用于 DMA 缓冲或关键数据                                    │ │
│  0x10000000 └─────────────────────────────────────────────────────────────┘ │
│                                                                              │
│  0x08080000 ┌─────────────────────────────────────────────────────────────┐ │
│             │ External FLASH (Alias) (最高 1MB+128KB)                     │ │
│             │  - 0x08080000 以上 = 实际 FLASH 起始 + 0x8000000            │ │
│  0x08000000 ├─────────────────────────────────────────────────────────────┤ │
│             │ Main FLASH (Code) + Alias at 0x00000000                    │ │
│             │                                                              │ │
│             │  ┌────────────────────────────────────────────────────────┐ │ │
│             │  │ 0x08080000 - 0x080FFFFF │  TFLM_FRAME (512KB-EXT)     │ │ │
│             │  ├────────────────────────────────────────────────────────┤ │ │
│             │  │ 0x08070000 - 0x0807FFFF │  APP_BACKUP (64KB)         │ │ │
│             │  ├────────────────────────────────────────────────────────┤ │ │
│             │  │ 0x08060000 - 0x0806FFFF │  TFLM_FRAME (64KB)         │ │ │
│             │  ├────────────────────────────────────────────────────────┤ │ │
│             │  │ 0x08040000 - 0x0805FFFF │  APP_BACKUP (128KB)        │ │ │
│             │  ├────────────────────────────────────────────────────────┤ │ │
│             │  │ 0x08020000 - 0x0803FFFF │  FLASH APP (128KB)         │ │ │
│             │  ├────────────────────────────────────────────────────────┤ │ │
│             │  │ 0x08010000 - 0x0801FFFF │  WEIGHTS (64KB)            │ │ │
│             │  ├────────────────────────────────────────────────────────┤ │ │
│             │  │ 0x0800C000 - 0x0800FFFF │  UNUSED_ONE (16KB)         │ │ │
│             │  ├────────────────────────────────────────────────────────┤ │ │
│             │  │ 0x08008000 - 0x0800BFFF │  METADATA (16KB)          │ │ │
│             │  ├────────────────────────────────────────────────────────┤ │ │
│             │  │ 0x08000000 - 0x08007FFF │  BOOTLOADER (32KB)        │ │ │
│             │  └────────────────────────────────────────────────────────┘ │ │
│  0x08000000 ├─────────────────────────────────────────────────────────────┤ │
│             │ Alias at 0x00000000 (启动时映射)                            │ │
│  0x00000000 └─────────────────────────────────────────────────────────────┘ │
│                                                                              │
│  0x00000000 ┌─────────────────────────────────────────────────────────────┐ │
│             │ Code Alias (镜像 FLASH)                                     │ │
│             │  - BOOT0/BOOT1 引脚决定从 0x00000000 还是 0x08000000 启动   │ │
│  0x00000000 └─────────────────────────────────────────────────────────────┘ │
└──────────────────────────────────────────────────────────────────────────────┘
```

### 2.2 实际使用的分区

| 区域 | 地址 | 大小 | 用途 | 备注 |
|------|------|------|------|------|
| **BOOTLOADER** | 0x08000000 | 32KB | 启动引导 | 固件升级入口 |
| **METADATA** | 0x08008000 | 16KB | 元数据 | 版本号、校验信息 |
| **UNUSED_ONE** | 0x0800C000 | 16KB | 预留 | 扩展用 |
| **WEIGHTS** | 0x08010000 | 64KB | 模型权重 | **可单独 OTA** |
| **FLASH (APP)** | 0x08020000 | 128KB | 应用程序 | 业务逻辑 |
| **APP_BACKUP** | 0x08040000 | 128KB | APP 备份 | OTA 升级用 |
| **TFLM_FRAME** | 0x08060000 | 128KB | TFLM 框架 | 推理引擎 |

### 2.3 为什么这样分区？

```
需求分析：
1. BOOTLOADER 独立 → 需要固定起始地址
2. TFLM 框架可能升级 → 需要独立区域
3. 模型权重经常更新 → 需要独立区域 (单独 OTA)
4. APP 业务逻辑 → 需要独立区域

┌──────────────┬──────────────┬──────────────┬──────────────┐
│  Bootloader  │  Metadata    │   Unused     │   Weights    │
│   (32KB)     │   (16KB)     │   (16KB)     │   (64KB)     │
│              │              │              │   ★OTA升级   │
├──────────────┼──────────────┴──────────────┼──────────────┤
│              │                              │              │
│  APP (128KB) │         TFLM_FRAME (128KB)  │ APP_BACKUP   │
│              │                              │   (128KB)    │
│  ★业务逻辑   │   ★推理框架 (24KB used)     │  ★OTA备份   │
│              │                              │              │
└──────────────┴──────────────────────────────┴──────────────┘
```

---

## 3. 链接脚本深度剖析

### 3.1 链接脚本的作用

```
┌─────────────────────────────────────────────────────────────────┐
│                        编译流程                                  │
├─────────────────────────────────────────────────────────────────┤
│                                                                 │
│  源代码 (.c/.cc)                                                 │
│       │                                                         │
│       ▼                                                         │
│  目标文件 (.o) ── 每个源文件独立编译                             │
│       │         - app.o: .text.app_*, .rodata.*, .data.*      │
│       │         - task.o: .text.task_*, .bss.task_*            │
│       │         - tflm.o: .text.tflite::*, .rodata.*           │
│       │                                                         │
│       ▼                                                         │
│  ┌─────────────────────────────────────────────────────────┐   │
│  │                    链接器 (ld)                           │   │
│  │                                                          │   │
│  │  输入:                                                   │   │
│  │    - app.o, task.o, mpu6050.o, ...                     │   │
│  │    - libtflmicro.a (静态库)                            │   │
│  │    - libwand.a (静态库)                                │   │
│  │    - libgcc.a, libc.a, ...                             │   │
│  │    - linker_script.ld                                  │   │
│  │                                                          │   │
│  │  链接脚本告诉链接器：                                   │   │
│  │    1. 有哪些内存区域可用 (MEMORY)                       │   │
│  │    2. 每个段放哪里 (SECTIONS)                          │   │
│  │    3. 地址如何计算                                       │   │
│  │                                                          │   │
│  └─────────────────────────────────────────────────────────┘   │
│                           │                                     │
│                           ▼                                     │
│                    链接产物 (.elf)                               │
│                    ├── .text (代码)                             │
│                    ├── .rodata (常量)                           │
│                    ├── .data (已初始化变量)                      │
│                    └── .bss (未初始化变量)                       │
│                           │                                     │
│                           ▼                                     │
│                    烧录文件 (.bin/.hex)                          │
└─────────────────────────────────────────────────────────────────┘
```

### 3.2 MEMORY 命令：声明内存区域

```ld
MEMORY
{
  /* RAM 区域 */
  RAM           (xrw) : ORIGIN = 0x20000000, LENGTH = 127K
  RESERVED_RAM  (rw)  : ORIGIN = 0x2001FC00, LENGTH = 1K
  CCMRAM        (xrw) : ORIGIN = 0x10000000, LENGTH = 64K

  /* FLASH 区域 */
  BOOTLOADER    (rx)  : ORIGIN = 0x08000000, LENGTH = 32K
  METADATA      (rx)  : ORIGIN = 0x08008000, LENGTH = 16K
  UNUSED_ONE    (rx)  : ORIGIN = 0x0800C000, LENGTH = 16K
  WEIGHTS       (rx)  : ORIGIN = 0x08010000, LENGTH = 64K    /* 模型权重，可OTA */
  FLASH         (rx)  : ORIGIN = 0x08020000, LENGTH = 128K   /* APP */
  APP_BACKUP    (rx)  : ORIGIN = 0x08040000, LENGTH = 128K  /* APP B */
  TFLM_FRAME    (rx)  : ORIGIN = 0x08060000, LENGTH = 128K  /* TFLM框架 */
}
```

**参数详解**：

| 参数 | 含义 | 可选值 |
|------|------|--------|
| 名称 | 区域标识符 | 自己定义，如 RAM、FLASH |
| 权限 | 读写执行属性 | r (读)、w (写)、x (执行) |
| ORIGIN | 起始地址 | 十六进制地址 |
| LENGTH | 区域大小 | 字节数，可用 K/M 后缀 |

**注意**：
- MEMORY 只是声明"有这些内存"，不分配具体内容
- 分配由 SECTIONS 命令完成

### 3.3 SECTIONS 命令：定义输出段

```ld
SECTIONS
{
  /* ============================================================ */
  /* 0. TFLM Framework - 放到 TFLM_FRAME 区域 (0x08060000) */
  /* ============================================================ */
  
  .tflm_text 0x08060000 : AT(0x08060000)
  {
    _tflm_text_start = .;
    
    /* 关键：强制从 libtflmicro.a 库中抓取所有 .text 段 */
    *libtflmicro.a:*(*.text*)
    *libtflmicro.a:*(*.text.*)
    
    /* 也抓取 AI_process.cc 的代码 */
    *libwand.a:*(*.text.GestureInference*)
    
    . = ALIGN(4);
    _tflm_text_end = .;
  } >TFLM_FRAME

  .tflm_rodata 0x08064000 : AT(0x08064000)
  {
    _tflm_rodata_start = .;
    *(.rodata.tflite*)
    *(.rodata.*tensorflow*)
    *(.rodata.fbs*)
    *(.rodata.schema*)
    . = ALIGN(4);
    _tflm_rodata_end = .;
  } >TFLM_FRAME

  /* ============================================================ */
  /* 1. 应用代码 - 放到 FLASH 区域 (0x08020000) */
  /* ============================================================ */

  .isr_vector : { KEEP(*(.isr_vector)) } >FLASH
  
  .text : { *(.text) *(.text*) ... } >FLASH
  
  .rodata : { *(.rodata) *(.rodata*) } >FLASH

  /* ============================================================ */
  /* 2. 模型权重 - 放到 WEIGHTS 区域 (0x08010000) */
  /* ============================================================ */

  .Tensorflow_weights : { KEEP(*(.Tensorflow_weights)) } >WEIGHTS
}
```

### 3.4 *libtflmicro.a:*(*.text*) 语法详解

这是**物理隔离的核心语法**，必须深入理解。

#### 3.4.1 链接脚本输入段描述格式

```
archive_name:member_name(section_pattern)
```

| 部分 | 含义 | 示例 |
|------|------|------|
| `archive_name` | 库文件名 | `libtflmicro.a` |
| `member_name` | 库中的 .o 文件 | `arm_nn_conv.c.obj` |
| `section_pattern` | 要匹配的段 | `*.text`, `*.rodata` |

#### 3.4.2 通配符规则

```ld
*libtflmicro.a:*(*.text*)
```

| 部分 | 通配符 | 匹配内容 |
|------|--------|----------|
| `*libtflmicro.a:` | 库名通配 | 匹配 `libtflmicro.a` |
| `*` | .o 文件通配 | 匹配所有目标文件 |
| `*(.text*)` | 段名通配 | 匹配所有以 `.text` 开头的段 |

#### 3.4.3 为什么用 .text* 而不是 .text？

```
编译器生成的段名类型：

.text                          ← 普通函数 (精确匹配)
.text.GestureInference_Init    ← 有前缀的函数
.text.arm_nn_conv_s8           ← CMSIS-NN 函数
.text._ZN6tflite19Micro...     ← C++ mangled names
.text.ARMCM4_Clock_Init        ← 平台特定函数

* (.text)   → 只匹配 .text (很少)
* (.text*)  → 匹配所有以 .text 开头的段 ✓
```

#### 3.4.4 实际匹配过程

```
libtflmicro.a 库结构：
┌────────────────────────────────────────────────────────────────┐
│ libtflmicro.a (静态库)                                          │
│                                                                 │
│  ├─ arm_nn_mat_mult_kernel_s8_s16.c.o                          │
│  │   ├─ .text.arm_nn_mat_mult_kernel_s8_s16      ✓ 匹配       │
│  │   ├─ .text.arm_nn_mat_mult_kernel_s8_s16_from  ✓ 匹配       │
│  │   └─ .rodata                                     ✗ 不匹配   │
│  │                                                          │
│  ├─ arm_nn_conv_s8.c.o                                          │
│  │   ├─ .text.arm_nn_conv_s8                  ✓ 匹配           │
│  │   ├─ .text.arm_nn_conv_wrapper_s8           ✓ 匹配         │
│  │   └─ .rodata                                     ✗ 不匹配   │
│  │                                                          │
│  ├─ micro_interpreter.cc.o                                     │
│  │   ├─ .text._ZN6tflite19MicroInterpreter4InitEv  ✓ 匹配     │
│  │   ├─ .text._ZN6tflite19MicroInterpreter3RunEv  ✓ 匹配     │
│  │   └─ .rodata._ZN6tflite...                    ✗ 不匹配     │
│  │                                                          │
│  └─ error_reporter.cc.o                                       │
│      ├─ .text._ZN6tflite13ErrorReporter10ReportfEv  ✓ 匹配   │
│      └─ .rodata                                     ✗ 不匹配   │
└────────────────────────────────────────────────────────────────┘
         │
         │ *libtflmicro.a:*(*.text*) 规则
         ▼
┌────────────────────────────────────────────────────────────────┐
│ 提取所有 .text* 段 → 放到 .tflm_text 输出段 → TFLM_FRAME       │
└────────────────────────────────────────────────────────────────┘
```

### 3.5 节区匹配顺序（最关键！）

**链接器按 SECTIONS 中定义的顺序处理节区。第一个匹配的规则会"抢走"输入段。**

```
链接器处理流程：

1. 输入段池 (初始状态)
   ┌────────────────────────────────────────────────────────┐
   │ [libtflmicro.a的.text] [wand.a的.text] [libgcc.a的.text] ...
   └────────────────────────────────────────────────────────┘

2. 处理 .tflm_text (第一个规则)
   ┌────────────────────────────────────────────────────────┐
   │ 规则: *libtflmicro.a:*(*.text*)                       │
   │ 匹配: libtflmicro.a 的所有 .text                      │
   │ 结果: → 放入 TFLM_FRAME (0x08060000)                 │
   └────────────────────────────────────────────────────────┘
   
   剩余:
   ┌────────────────────────────────────────────────────────┐
   │ [wand.a的.text] [libgcc.a的.text] [libc.a的.text] ...
   └────────────────────────────────────────────────────────┘

3. 处理 .tflm_rodata (第二个规则)
   ┌────────────────────────────────────────────────────────┐
   │ 规则: *(.rodata.tflite*) 等                           │
   │ 匹配: TFLM 相关的 rodata                              │
   │ 结果: → 放入 TFLM_FRAME (0x08064000)                 │
   └────────────────────────────────────────────────────────┘

4. 处理 .text (第三个规则)
   ┌────────────────────────────────────────────────────────┐
   │ 规则: *(.text) *(.text*)                              │
   │ 匹配: 所有剩余的 .text                                │
   │ 结果: → 放入 FLASH (0x08020000)                       │
   └────────────────────────────────────────────────────────┘
```

**如果顺序错了会怎样？**

```ld
/* 错误写法：.text 在前面 */
SECTIONS
{
  .text : { *(.text) *(.text*) } >FLASH   /* 先抢走所有代码 */
  
  .tflm_text 0x08060000 : {               /* 这里什么都匹配不到了！*/
    *libtflmicro.a:*(*.text*)             /* TFLM_FRAME 会是空的 */
  } >TFLM_FRAME
}
```

### 3.6 VMA vs LMA

```
VMA (Virtual Memory Address) = 运行时地址 (链接地址)
LMA (Load Memory Address)    = 烧录地址 (存储地址)

典型场景：代码在 FLASH，烧录后复制到 RAM 运行
─────────────────────────────────────────────────────────────
.text : AT(0x08064000)  >RAM
{
  *(.text)
} >RAM

LMA = 0x08064000  → 烧录到 FLASH 这个位置
VMA = 0x20000000  → 运行在 RAM 这个位置

启动代码 (crt0.s) 会做这个复制:
  for (i = 0; i < _edata - _sdata; i++) {
    *(dest++) = *(src++);  // 从 LMA 复制到 VMA
  }

我们的场景：VMA = LMA（不需要复制）
─────────────────────────────────────────────────────────────
.tflm_text 0x08060000 : AT(0x08060000)
{
  *libtflmicro.a:*(*.text*)
} >TFLM_FRAME

LMA = 0x08060000  → 烧录到 TFLM_FRAME
VMA = 0x08060000  → 直接在 TFLM_FRAME 执行
```

### 3.7 完整的链接脚本关键部分

```ld
/* ============================================================ */
/* MEMORY: 声明可用的内存区域 */
/* ============================================================ */
MEMORY
{
  RAM           (xrw) : ORIGIN = 0x20000000, LENGTH = 127K
  RESERVED_RAM  (rw)  : ORIGIN = 0x2001FC00, LENGTH = 1K
  CCMRAM        (xrw) : ORIGIN = 0x10000000, LENGTH = 64K
  BOOTLOADER    (rx)  : ORIGIN = 0x08000000, LENGTH = 32K
  WEIGHTS       (rx)  : ORIGIN = 0x08010000, LENGTH = 64K
  FLASH         (rx)  : ORIGIN = 0x08020000, LENGTH = 128K
  TFLM_FRAME    (rx)  : ORIGIN = 0x08060000, LENGTH = 128K
}

/* ============================================================ */
/* SECTIONS: 分配输出段 */
/* ============================================================ */
SECTIONS
{
  /* -------- 1. TFLM 框架代码 (必须在 .text 之前) -------- */
  .tflm_text 0x08060000 : AT(0x08060000)
  {
    _tflm_text_start = .;
    *libtflmicro.a:*(*.text*)      /* 从 TFLM 库抓取所有代码段 */
    *libwand.a:*(*.text.GestureInference*)  /* 抓取 AI 接口函数 */
    . = ALIGN(4);
    _tflm_text_end = .;
  } >TFLM_FRAME

  /* -------- 2. TFLM 只读数据 -------- */
  .tflm_rodata 0x08064000 : AT(0x08064000)
  {
    _tflm_rodata_start = .;
    *(.rodata.tflite*)
    *(.rodata.fbs*)
    . = ALIGN(4);
    _tflm_rodata_end = .;
  } >TFLM_FRAME

  /* -------- 3. 中断向量表 (必须在 FLASH 最前面) -------- */
  .isr_vector :
  {
    KEEP(*(.isr_vector))
  } >FLASH

  /* -------- 4. 应用代码 -------- */
  .text :
  {
    *(.text)           /* 普通代码 */
    *(.text*)          /* 带前缀的代码 */
    *(.glue_7)         /* ARM/Thumb 粘合代码 */
    *(.glue_7t)
    *(.eh_frame)       /* 异常处理帧 */
    KEEP (*(.init))
    KEEP (*(.fini))
    _etext = .;
  } >FLASH

  /* -------- 5. 只读数据 -------- */
  .rodata :
  {
    *(.rodata)
    *(.rodata*)
  } >FLASH

  /* -------- 6. 已初始化数据 (烧录在 FLASH，运行在 RAM) -------- */
  .data : AT(LOADADDR(.text) + SIZEOF(.text))
  {
    _sdata = .;
    *(.data)
    *(.data*)
    *(.RamFunc)        /* RAM 函数 */
    _edata = .;
  } >RAM AT> FLASH

  /* -------- 7. 未初始化数据 (只占用 RAM) -------- */
  .bss :
  {
    _sbss = .;
    *(.bss)
    *(.bss*)
    *(COMMON)
    _ebss = .;
  } >RAM

  /* -------- 8. 模型权重 (独立分区，支持 OTA) -------- */
  .Tensorflow_weights :
  {
    KEEP(*(.Tensorflow_weights))
  } >WEIGHTS
}
```

---

## 4. CMake 构建系统

### 4.1 构建层次结构

```
项目根 CMakeLists.txt
    │
    ├── Driver/CMakeLists.txt
    │   ├── add_subdirectory(Hal)           → HAL 驱动库
    │   ├── add_subdirectory(CMSIS-DSP)     → DSP 库
    │   └── add_subdirectory(tflm_Cortex_M4) → TFLM 库
    │
    └── os/app/wand/CMakeLists.txt
        ├── 收集所有源文件
        ├── target_link_libraries(wand PRIVATE tflmicro)  ← 链接 TFLM
        └── target_link_options(wand PRIVATE -Txxx.ld)   ← 使用链接脚本
```

### 4.2 TFLM 库构建 (tflm_Cortex_M4/CmakeLists.txt)

```cmake
# ===== 1. 收集所有 TFLM 源文件 =====
set(TFLM_ROOT ${CMAKE_CURRENT_LIST_DIR})

file(GLOB_RECURSE TFLM_ALL_SOURCES
    ${TFLM_ROOT}/*.cc    # C++ 源文件
    ${TFLM_ROOT}/*.c     # C 源文件
)

# ===== 2. 排除不需要的模块 (按目录) =====
foreach(_exclude_dir
    SVDFunctions    # 不需要的 LSTM 变体
    LSTMFunctions   # 不需要的 LSTM 函数
)
    list(FILTER TFLM_ALL_SOURCES EXCLUDE REGEX 
        "cmsis_nn/Source/${_exclude_dir}/")
endforeach()

# ===== 3. 排除不需要的模块 (按文件名模式) =====
# 测试代码 (~97KB)
foreach(_exclude_pattern
    "test_helpers\\.cc$"
    "kernel_runner\\.cc$"
    "mock_micro_graph\\.cc$"
    "recording_micro"
    # 信号处理 (手势不需要)
    "/signal/"
    # 不需要的算子
    "lstm_eval\\.cc$"
    "decompress\\.cc$"
    "transpose_conv\\.cc$"
    "ethosu\\.cc$"
    "elementwise\\.cc$"
    # ... 还有很多
)
    list(FILTER TFLM_ALL_SOURCES EXCLUDE REGEX "${_exclude_pattern}")
endforeach()

# ===== 4. 确保必要的模块被包含 =====
# Reshape 算子被过滤掉了，需要手动添加
list(APPEND TFLM_ALL_SOURCES
    ${TFLM_ROOT}/tensorflow/lite/micro/kernels/reshape.cc
)

# ===== 5. 添加 AI 接口层 (跨区调用封装) =====
# 这是关键！AI_process.cc 被加入 tflmicro 库
# 因此它会被 *libtflmicro.a:*(*.text*) 规则捕获
list(APPEND TFLM_ALL_SOURCES
    ${CMAKE_SOURCE_DIR}/os/app/wand/AI/src/AI_process.cc
)

# ===== 6. 创建静态库 =====
add_library(tflmicro STATIC ${TFLM_ALL_SOURCES})

# ===== 7. 头文件路径 =====
target_include_directories(tflmicro PUBLIC
    ${TFLM_ROOT}
    ${TFLM_ROOT}/tensorflow
    ${TFLM_ROOT}/third_party/cmsis_nn/Include
    ${TFLM_ROOT}/third_party/flatbuffers/include
    ${CMAKE_SOURCE_DIR}/Driver/Hal/CMSIS/Include
    ${CMAKE_SOURCE_DIR}/os/app/wand/AI/inc  # AI 接口头文件
)

# ===== 8. 编译选项 (关键！) =====
target_compile_options(tflmicro PRIVATE
    -DTF_LITE_STATIC_MEMORY      # 静态内存模式 (嵌入式必需)
    -DTFLITE_CORRECT_SIZE_DETECTION
    -DCMSIS_NN                   # 启用 CMSIS-NN 优化
    -Wno-unused-function
    -ffunction-sections          # 每个函数一个段 (便于链接器裁剪)
    -fdata-sections              # 每个数据一个段
    -fPIC                        # 位置无关代码 ← 关键！
)

# ===== 9. 链接依赖 =====
target_link_libraries(tflmicro PUBLIC m Hal_Lib)
```

### 4.3 APP 构建 (wand/CMakeLists.txt)

```cmake
# ===== 1. 收集所有 APP 源文件 =====
file(GLOB_RECURSE TASK_SRCS ${CMAKE_CURRENT_SOURCE_DIR}/Task/src/*.c)
file(GLOB_RECURSE DRIVER_SRCS ${CMAKE_CURRENT_SOURCE_DIR}/driver/bsp/src/*.c)
# ... 其他源文件

# ===== 2. 注意：AI_process.cc 不在这里编译！=====
# 它已经在 tflmicro 库中编译了
# 如果在这里也编译，会导致重复定义错误

set(WAND_ALL_SRCS
    ${HAL_CORE_SRCS}
    ${TASK_SRCS}
    ${DRIVER_SRCS}
    ${DEVICE_SRCS}
    ${ALGORITHM_SRCS}
    ${SERVICE_SRCS}
    # 注意：AI_process.cc 已移至 tflmicro 库
)

# ===== 3. 创建可执行文件 =====
add_executable(wand
    ${CMAKE_CURRENT_SOURCE_DIR}/board_config/f407/stratup/startup_stm32f407xx.s
    ${WAND_ALL_SRCS}
)

# ===== 4. 链接 TFLM 库 (关键！) =====
target_link_libraries(wand PRIVATE
    Hal_Lib
    SEGGER
    os_rtos_lib
    CMSISDSP
    
    # ===== 关键：whole-archive 展开静态库 =====
    # 这确保 tflmicro 库中的所有 .o 文件都被提取
    # 这样链接脚本的 *libtflmicro.a:*(*.text*) 才能匹配到
    -Wl,--whole-archive
    tflmicro        # TFLM 库
    -Wl,--no-whole-archive
    
    stdc++          # C++ 标准库
    m               # 数学库
)

# ===== 5. 链接选项 =====
target_link_options(wand PRIVATE
    -Wl,--gc-sections           # 删除未使用的代码
    --specs=nosys.specs         # 无系统调用
    -u _printf_float            # 保留浮点 printf
    # ===== 关键：指定链接脚本 =====
    -T${CMAKE_CURRENT_SOURCE_DIR}/board_config/f407/linker/STM32F407XX_FLASH.ld
    -Wl,-Map=${CMAKE_BINARY_DIR}/wand.map   # 生成 map 文件
)
```

### 4.4 为什么需要 --whole-archive？

```
Without --whole-archive:
────────────────────────────────────────────
链接器只提取被引用的 .o 文件

libtflmicro.a:
├─ arm_nn_conv.c.o     ← 被引用 ✓ 提取
├─ arm_nn_matmul.c.o   ← 被引用 ✓ 提取  
├─ micro_interpreter.o  ← 被引用 ✓ 提取
└─ unused_kernel1.c.o  ← 未被引用 ✗ 丢弃

结果：链接器看不到所有的 .text，无法用 *libtflmicro.a:*(*.text*) 匹配

With --whole-archive:
────────────────────────────────────────────
强制展开整个静态库

libtflmicro.a:
├─ arm_nn_conv.c.o     ✓ 提取
├─ arm_nn_matmul.c.o   ✓ 提取
├─ micro_interpreter.o ✓ 提取
├─ unused_kernel1.c.o  ✓ 提取 (--gc-sections 后续会删除)
└─ ...

结果：所有 .o 文件都被提取，链接脚本可以匹配
```

---

## 5. 跨区调用接口层

### 5.1 AI_process.h 接口定义

```c
/**
 * @file AI_process.h
 * @brief 手势识别推理接口 (供 APP 调用)
 */

/* 防止 C++ 编译器 mangling */
#ifdef __cplusplus
extern "C" {
#endif

/* ========== 常量定义 ========== */
#define GESTURE_WINDOW_SIZE 100   /* 输入帧数（匹配模型 shape [1,100,7]） */
#define GESTURE_INPUT_DIM 7       /* 每帧维度: qw,qx,qy,qz,ax,ay,az */
#define GESTURE_NUM_CLASSES 3     /* 类别数: circle, no_motion, sqa */

/* ========== 类型定义 ========== */
typedef enum {
  GESTURE_CIRCLE = 0,
  GESTURE_NO_MOTION = 1,
  GESTURE_SQA = 2,
  GESTURE_UNKNOWN = -1
} GestureClass;

typedef struct {
  float qw, qx, qy, qz;  /* 四元数 (EKF 融合输出) */
  float ax, ay, az;       /* 加速度计 */
} GestureFrame;

typedef struct {
  GestureClass label;               /* 预测类别 */
  float scores[GESTURE_NUM_CLASSES]; /* 各类得分 */
  float confidence;                  /* 最高得分 */
} GestureResult;

/* ========== 导出函数 ========== */
int GestureInference_Init(void);                              /* 初始化 */
int GestureInference_Run(const GestureFrame *frames,          /* 推理 */
                        GestureResult *result);
const char *GestureInference_LabelName(GestureClass label);  /* 标签名 */

#ifdef __cplusplus
}
#endif
```

### 5.2 AI_process.cc 实现

```cpp
/**
 * @file AI_process.cc
 * @brief TFLM 推理实现 (放在 TFLM_FRAME)
 */

#include "AI_process.h"
#include "model_data.h"              /* gesture_model_tflite[] */
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/micro/micro_mutable_op_resolver.h"
#include "tensorflow/lite/micro/system_setup.h"

/* ============================================================ */
/* 关键宏：强制代码放到 TFLM_FRAME                               */
/* ============================================================ */
#define TFLM_FRAME_SECTION __attribute__((section(".tflm_text")))

/* ============================================================ */
/* 静态资源 (全局，初始化一次)                                   */
/* ============================================================ */
static uint8_t s_tensor_arena[64 * 1024] __attribute__((aligned(16)));
static const tflite::Model *s_model = nullptr;
static tflite::MicroMutableOpResolver<7> s_resolver;
static uint8_t s_interpreter_buf[sizeof(tflite::MicroInterpreter)]
    __attribute__((aligned(16)));
static tflite::MicroInterpreter *s_interpreter = nullptr;
static int s_initialized = 0;

/* ============================================================ */
/* 导出函数 (供 APP 调用) - 必须放在 TFLM_FRAME                  */
/* ============================================================ */
extern "C" {

/* Init - 强制放到 .tflm_text */
TFLM_FRAME_SECTION
int GestureInference_Init(void) {
  if (s_initialized) return 0;

  /* 1. 加载模型 */
  s_model = tflite::GetModel(gesture_model_tflite);

  /* 2. 注册算子 (只用 7 个，必须与模型 operator_codes 一一对应) */
  s_resolver.AddExpandDims();    // 维度扩展: (batch, 7) → (batch, 1, 7)
  s_resolver.AddConv2D();
  s_resolver.AddMaxPool2D();
  s_resolver.AddMean();
  s_resolver.AddFullyConnected();
  s_resolver.AddSoftmax();
  s_resolver.AddReshape();

  /* 3. 创建解释器 (placement new，不用 heap) */
  s_interpreter = new (s_interpreter_buf) tflite::MicroInterpreter(
      s_model, s_resolver, s_tensor_arena, sizeof(s_tensor_arena));

  /* 4. 分配张量 */
  s_interpreter->AllocateTensors();

  s_initialized = 1;
  return 0;
}

/* Run - 强制放到 .tflm_text */
TFLM_FRAME_SECTION
int GestureInference_Run(const GestureFrame *frames, GestureResult *result) {
  if (!s_initialized) return -1;

  /* 1. 获取输入张量 */
  TfLiteTensor *input = s_interpreter->input(0);
  int8_t *input_data = input->data.int8;

  /* 2. 量化输入 (float → int8) */
  for (int t = 0; t < GESTURE_WINDOW_SIZE; t++) {
    float raw[7] = {frames[t].qw, frames[t].qx, frames[t].qy,
                    frames[t].qz, frames[t].ax, frames[t].ay, frames[t].az};
    for (int d = 0; d < 7; d++) {
      int32_t q = (int32_t)(raw[d] / input->params.scale + 
                            input->params.zero_point + 0.5f);
      input_data[t * 7 + d] = (int8_t)(q > 127 ? 127 : (q < -128 ? -128 : q));
    }
  }

  /* 3. 执行推理 */
  s_interpreter->Invoke();

  /* 4. 反量化输出 */
  TfLiteTensor *output = s_interpreter->output(0);
  int8_t *output_data = output->data.int8;
  
  float max_score = -1.0f;
  int max_idx = 0;
  for (int i = 0; i < 3; i++) {
    float score = output->params.scale * 
                  (float)(output_data[i] - output->params.zero_point);
    result->scores[i] = score;
    if (score > max_score) {
      max_score = score;
      max_idx = i;
    }
  }
  result->label = (GestureClass)max_idx;
  result->confidence = max_score;

  return 0;
}

/* LabelName */
TFLM_FRAME_SECTION
const char *GestureInference_LabelName(GestureClass label) {
  switch (label) {
    case GESTURE_CIRCLE: return "circle";
    case GESTURE_NO_MOTION: return "no_motion";
    case GESTURE_SQA: return "sqa";
    default: return "unknown";
  }
}

} /* extern "C" */
```

### 5.3 跨区调用原理

```
┌────────────────────────────────────────────────────────────────────────────┐
│                              APP (0x08020000)                              │
│                                                                            │
│  task_guster.c:                                                            │
│  ┌──────────────────────────────────────────────────────────────────────┐  │
│  │ GestureInference_Init();    // 调用 TFLM_FRAME 的函数               │  │
│  │ GestureInference_Run(...);  // 调用 TFLM_FRAME 的函数               │  │
│  └──────────────────────────────────────────────────────────────────────┘  │
│                                                                            │
│  编译时，链接器看到：                                                      │
│    未定义引用: GestureInference_Init                                     │
│    未定义引用: GestureInference_Run                                      │
│                              │                                             │
│                              ▼ 链接器查找符号                              │
│  符号表: GestureInference_Init = 0x08067c5c (在 libtflmicro.a 中)         │
│          GestureInference_Run = 0x08067ad8                                │
│                                                                            │
│  生成调用指令:                                                             │
│    BLX 0x08067c5c   或   LDR r0, =0x08067c5c; BLX r0                     │
│                                                                            │
└────────────────────────────────────────────────────────────────────────────┘
                                    │
                                    │ 跨区跳转 (~256KB)
                                    ▼
┌────────────────────────────────────────────────────────────────────────────┐
│                          TFLM_FRAME (0x08060000)                          │
│                                                                            │
│  AI_process.cc (编译后):                                                   │
│  ┌──────────────────────────────────────────────────────────────────────┐  │
│  │ 0x08067c5c: GestureInference_Init()                                 │  │
│  │ 0x08067ad8: GestureInference_Run()                                  │  │
│  │                                                                          │  │
│  │ 内部调用:                                                              │  │
│  │   tflite::MicroInterpreter::Invoke()                                 │  │
│  │     └── CMSIS-NN: arm_nn_conv_s8()                                   │  │
│  │          └── arm_nn_mat_mult_kernel_s8_s16()                         │  │
│  └──────────────────────────────────────────────────────────────────────┘  │
│                                                                            │
│  这些都在 0x08060000 区域                                                  │
└────────────────────────────────────────────────────────────────────────────┘
```

### 5.4 extern "C" 为什么必须？

```
没有 extern "C"：
─────────────────────────────────────────────────────────────────────────────
TFLM (C++) 编译:
  int GestureInference_Init() { ... }
  符号名: _ZN16GestureInference4InitEv  (C++ mangling)

APP (C) 编译:
  extern int GestureInference_Init(void);
  调用:  BL GestureInference_Init  (查找 "GestureInference_Init")

链接器:
  查找 "GestureInference_Init" → 未找到！
  因为实际符号名是 "_ZN16GestureInference4InitEv"
  → 链接错误！


有 extern "C"：
─────────────────────────────────────────────────────────────────────────────
TFLM (C++) 编译:
  extern "C" {
    int GestureInference_Init() { ... }
  }
  符号名: GestureInference_Init  (无 mangling)

APP (C) 编译:
  extern int GestureInference_Init(void);
  调用:  BL GestureInference_Init  (查找 "GestureInference_Init")

链接器:
  查找 "GestureInference_Init" → 找到！
  → 链接成功
```

---

## 6. 模型权重分离

### 6.1 模型数据定义 (model_data.h)

```c
/**
 * @file model_data.h
 * @brief TFLite 模型数据 (自动生成)
 */

/* 关键：放到 .Tensorflow_weights 节 (WEIGHTS 区域) */
#define WEIGHT_MEM __attribute__((section(".Tensorflow_weights")))

/* 模型数组，强制放到 WEIGHTS (0x08010000) */
WEIGHT_MEM const unsigned char gesture_model_tflite[] = {
    /* FlatBuffer 二进制格式的 TFLite 模型 */
    0x20, 0x00, 0x00, 0x00, 0x54, 0x46, 0x4c, 0x33,  ...
    /* ... 约 21KB ... */
};

/* 模型大小常量 */
extern const unsigned int gesture_model_tflite_len;
```

### 6.2 链接脚本中的权重区域

```ld
/* Tensorflow 模型权重 (在 0x08010000) */
.Tensorflow_weights :
{
  . = ALIGN(4);
  KEEP(*(.Tensorflow_weights))    /* KEEP 防止被 --gc-sections 删除 */
  . = ALIGN(4);
} >WEIGHTS
```

### 6.3 为什么权重要独立分区？

```
┌─────────────────────────────────────────────────────────────────┐
│                         OTA 升级场景                             │
├─────────────────────────────────────────────────────────────────┤
│                                                                  │
│  Bootloader                                                      │
│   │                                                               │
│   │ 读取 WEIGHTS 区域更新包                                       │
│   ▼                                                               │
│   ┌─────────────────────────────────────────────────────────┐    │
│   │ New Weights Package:                                    │    │
│   │   - CRC 校验                                             │    │
│   │   - 版本号                                               │    │
│   │   - 模型数据 (~21KB)                                     │    │
│   └─────────────────────────────────────────────────────────┘    │
│   │                                                               │
│   │ 烧录到 WEIGHTS 区域 (0x08010000)                           │
│   ▼                                                               │
│   ┌─────────────────────────────────────────────────────────┐    │
│   │ WEIGHTS (64KB)                                          │    │
│   │  ┌─────────────────┐                                    │    │
│   │  │  New Model      │ ← 覆盖旧模型                        │    │
│   │  │  (~21KB)        │                                    │    │
│   │  └─────────────────┘                                    │    │
│   │                                                          │    │
│   │  [预留空间 ~40KB]                                        │    │
│   └─────────────────────────────────────────────────────────┘    │
│                                                                  │
│  优势：                                                           │
│  1. 升级只传输模型数据 (~21KB)，不传整个固件 (~120KB)            │
│  2. TFLM_FRAME 和 APP 不受影响                                  │
│  3. 升级失败可以回退到旧模型                                      │
│                                                                  │
└─────────────────────────────────────────────────────────────────┘
```

### 6.4 权重区域的验证

```bash
# 查看 map 文件中 WEIGHTS 区域
grep -A5 "\.Tensorflow_weights" wand.map

# 结果应该类似：
.Tensorflow_weights
                0x08010000       0x53c0
 *(.Tensorflow_weights)
 .Tensorflow_weights
                0x08010000       0x53c0 os/app/wand/AI/AI/inc/model_data.h.obj
                0x080153c0                _eweights = .

# 0x53c0 = 21440 bytes ≈ 21KB (符合预期)
```

---

## 7. ELF 文件与段结构

### 7.1 ELF 文件格式

```
┌─────────────────────────────────────────────────────────────────────────┐
│ ELF Header                                                                │
│  - Magic: 0x7F 'E' 'L' 'F'                                               │
│  - Class: ELF32                                                          │
│  - Machine: ARM                                                          │
│  - Entry point: 0x08020000 (Reset_Handler)                              │
├─────────────────────────────────────────────────────────────────────────┤
│ Section Header Table                                                     │
│  ┌──────────────┬──────────┬──────────┬─────────────────────────────┐   │
│  │ Name         │ Addr     │ Size     │ Content                     │   │
│  ├──────────────┼──────────┼──────────┼─────────────────────────────┤   │
│  │ .isr_vector  │ 0x08020000│ 0x188   │ 中断向量表                   │   │
│  │ .text        │ 0x08020190│ 0x17e54 │ APP 代码                    │   │
│  │ .tflm_text   │ 0x08060000│ 0x7e7c  │ TFLM 代码                   │   │
│  │ .rodata      │ 0x0803a000│ 0x2xxx  │ APP 常量                    │   │
│  │ .tflm_rodata │ 0x08064000│ 0xxx    │ TFLM 常量                   │   │
│  │ .data        │ 0x20000000│ 0x4d4   │ 已初始化变量                 │   │
│  │ .bss         │ 0x200004d4│ 0x400   │ 未初始化变量                 │   │
│  │ .Tensorflow_ │ 0x08010000│ 0x53c0  │ 模型权重                     │   │
│  └──────────────┴──────────┴──────────┴─────────────────────────────┘   │
├─────────────────────────────────────────────────────────────────────────┤
│ Section Data (实际二进制内容)                                            │
│  ┌─────────────────────────────────────────────────────────────────┐   │
│  │ .isr_vector [0x188 bytes]                                       │   │
│  │ .text [0x17e54 bytes]                                           │   │
│  │ .tflm_text [0x7e7c bytes] ← TFLM 代码 (跳跃到 0x08060000)        │   │
│  │ .rodata [常量数据]                                               │   │
│  │ .tflm_rodata [TFLM 常量]                                         │   │
│  │ .Tensorflow_weights [0x53c0 bytes] ← 模型权重 (0x08010000)       │   │
│  │ .data [变量初始值]                                               │   │
│  │ (.bss 不占用文件空间，只在内存中分配)                             │   │
│  └─────────────────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────────────────┘
```

### 7.2 .text 段机器码示例

```c
// C 源代码
int add(int a, int b) {
    return a + b;
}
```

编译后 .text 段内容：
```
地址        机器码          反汇编
─────────────────────────────────────────────────────────
0x08020190: 0x1840        MOVS    r0, #64        ; a = 64
0x08020192: 0x1841        MOVS    r1, #65        ; b = 65  
0x08020194: 0x1808        ADDS    r0, r0, r1     ; r0 = a + b
0x08020196: 0x4770        BX      lr             ; return
```

### 7.3 map 文件解读

```
# 查看 TFLM_FRAME 区域的符号
$ grep "0x0806" wand.map | grep "libtflmicro" | head -20

.tflm_text     0x08060000      0x7e7c
 .text         0x08060000       0x47e .../libtflmicro.a(arm_nn_mat_mult_kernel_row_offset_s8_s16.c.obj)
                0x08060000                arm_nn_mat_mult_kernel_row_offset_s8_s16
                0x08060000                arm_nn_mat_mult_kernel_row_offset_s8_s16_from_ref
 .text         0x08060480       0x7c0 .../libtflmicro.a(arm_nn_mat_mult_kernel_s16.c.obj)
                0x08060480                arm_nn_mat_mult_kernel_s16
 .text         0x08060c40       0x9e6 .../libtflmicro.a(arm_nn_mat_mult_kernel_s4_s16.c.obj)
                0x08060c40                arm_nn_mat_mult_kernel_s4_s16
 ...
                0x08067ad8                GestureInference_Run
                0x08067c28                GestureInference_LabelName
                0x08067c5c                GestureInference_Init

# 解读：
# .tflm_text 节: 起始 0x08060000，大小 0x7e7c (32444 bytes)
# arm_nn_mat_mult_kernel_s16: 起始 0x08060480，大小 0x7c0 (1984 bytes)
# GestureInference_Run: 起始 0x08067ad8 (导出给 APP 调用)
```

---

## 8. 关键技术问题解析

### Q1: 为什么 APP 调用 TFLM_FRAME 不需要特殊处理？

**答**：ARM Cortex-M 使用统一线性地址空间，所有 FLASH 地址都是直接可访问的。

```
APP 调用 GestureInference_Run (地址 0x08067ad8):

编译时: BL 0x08067ad8  (或 LDR pc, =0x08067ad8)
       ↓
运行时: CPU 直接跳转到 0x08067ad8 执行
       │
       ├── 0x08067ad8 在 FLASH 范围内
       ├── FLASH 支持 XIP (Execute In Place)
       └── Cortex-M 无 MMU，直接物理地址访问

跨区距离: 0x08067ad8 - 0x08020000 = 0x47ad8 (约 287KB)
ARM BL 指令范围: ±32MB (Thumb) 或 ±4GB (ARM)
所以 287KB 完全可以直接跳转。
```

### Q2: --whole-archive 是什么？为什么要用它？

**答**：静态库链接的默认行为是"只提取被引用的目标文件"。

```
libtflmicro.a 结构：
┌─────────────────────────────────────────────────┐
│ libtflmicro.a                                    │
│  ├─ conv.o    ← 被 MicroInterpreter 引用 ✓        │
│  ├─ matmul.o  ← 被 Conv 引用 ✓                   │
│  ├─ softmax.o ← 被 APP 调用 ✓                     │
│  └─ lstm.o    ← 没人用 ✗                         │
└─────────────────────────────────────────────────┘

默认链接行为：
链接器扫描 tflmicro，只提取被引用的 .o：
  conv.o ✓, matmul.o ✓, softmax.o ✓, lstm.o ✗

问题：链接脚本 *libtflmicro.a:*(*.text*) 看不到 lstm.o 的 .text
因为 lstm.o 根本没被提取！

--whole-archive 效果：
强制展开整个库，提取所有 .o：
  conv.o ✓, matmul.o ✓, softmax.o ✓, lstm.o ✓
然后 --gc-sections 删除 lstm.o 中未使用的代码。
```

### Q3: -fPIC 是什么？为什么不需要它？

**答**：-fPIC 生成位置无关代码，通常用于动态链接库。

```
-fPIC 代码特点：
- 使用相对地址或 GOT/GP 间接访问数据和函数
- 可以加载到任意地址执行
- 适合共享库 (Linux .so, Windows .dll)

我们的场景：
- 固件编译为静态链接，不是动态库
- 代码链接到固定地址 (0x08060000)
- 不需要加载到"任意地址"

链接器会为 PIC 代码生成：
  LDR r0, [gp, #offset]    ; 通过 GOT 间接访问
而不是：
  LDR r0, =symbol          ; 直接加载绝对地址

我们使用了 -fPIC，但链接器仍然会生成绝对地址，
因为最终是静态链接，不是动态加载。

实际上，在嵌入式固件中：
- -fPIC 主要作用是让链接器使用 -ffunction-sections
- 配合 --gc-sections 删除未使用代码
- 最终生成的代码仍然是位置相关的
```

### Q4: TFLM 的 Tensor Arena 为什么放在 .data 而非栈？

```c
// AI_process.cc 中
static uint8_t s_tensor_arena[64 * 1024] __attribute__((aligned(16)));
```

**答**：三个原因：
1. **TFLM 需要持久化内存**：解释器需要长期持有张量缓冲区，不能用栈（栈会随函数返回释放）
2. **大内存分配**：64KB 的栈分配可能导致栈溢出
3. **静态生命周期**：模型只初始化一次，arena 应该贯穿整个程序运行

### Q5: 为什么用 placement new 而不用 new？

```c
// AI_process.cc 中
s_interpreter = new (s_interpreter_buf) tflite::MicroInterpreter(...);
```

**答**：嵌入式系统通常禁用动态内存分配（heap）。

```
常规 new:
  void* operator new(size_t size) {
      return malloc(size);  // 需要 heap
  }

placement new:
  void* operator new(size_t, void* ptr) {
      return ptr;  // 直接返回指定缓冲区
  }

使用 placement new：
1. s_interpreter_buf 是静态分配的 60KB 缓冲区
2. 不需要动态分配 (no heap)
3. 解释器对象直接构造在缓冲区中
4. 避免了 malloc/free 带来的碎片化和不确定性
```

### Q6: 链接脚本中的 KEEP() 是什么？

```ld
KEEP(*(.isr_vector))        /* 防止被 --gc-sections 删除 */
KEEP(*(.Tensorflow_weights)) /* 同上 */
```

**答**：--gc-sections 会删除"未使用"的段，但中断向量表和模型权重必须保留。

```
链接器认为"未使用"的标准：
- 没有被任何符号引用
- 没有函数指针指向

中断向量表：
- g_pfnVectors 是数组，但它本身没被显式引用
- --gc-sections 可能认为它是"垃圾"而删除
- KEEP() 强制保留

模型权重：
- gesture_model_tflite[] 被代码引用
- 但编译器可能看不到这种"数据引用"
- KEEP() 强制保留
```

---

## 9. 面试核心问题

### Q1: 简述链接脚本的作用

**答**：链接脚本告诉链接器如何将多个目标文件(.o)组合成最终的可执行文件(.elf)。主要完成：
1. **声明内存区域** (MEMORY)：告诉链接器有哪些可用的内存（地址、长度、权限）
2. **分配输出段** (SECTIONS)：定义每个段(.text, .data, .rodata等)放到哪个内存区域
3. **设置符号值**：如 _start, _estack, _etext 等
4. **控制对齐和填充**：确保地址对齐到指定边界

### Q2: 什么是 VMA 和 LMA？有什么区别？

**答**：
- **VMA (Virtual Memory Address)**：程序运行时使用的地址（链接地址）
- **LMA (Load Memory Address)**：程序烧录/存储时的地址（加载地址）

典型场景是代码从 FLASH 加载到 RAM 运行：
```ld
.text : AT(0x08060000) >RAM
```
- LMA=0x08060000：烧录到 FLASH
- VMA=0x20000000：运行在 RAM
- 启动代码负责从 LMA 复制到 VMA

### Q3: 链接脚本中 *libtflmicro.a:*(*.text*) 是什么意思？

**答**：
- `*libtflmicro.a:`：匹配名为 libtflmicro.a 的静态库
- `*`：匹配库中任意目标文件名
- `*(.text*)`：匹配所有以 .text 开头的段

整体意思是"从 libtflmicro.a 库中提取所有 .text 段"。

### Q4: 为什么要把 .tflm_text 放在 .text 之前？

**答**：链接器按 SECTIONS 中的顺序处理节区。第一个匹配的规则会"抢走"输入段。

```
错误顺序：
  .text { *(.text) }           ← 先抢走所有代码
  .tflm_text { ... }          ← 什么都匹配不到

正确顺序：
  .tflm_text { *libtflmicro.a:*(*.text*) }  ← 先抢走 TFLM 代码
  .text { *(.text) }           ← 剩余的给 APP
```

### Q5: extern "C" 的作用是什么？

**答**：
1. 防止 C++ 编译器对函数名进行 name mangling
2. 使 C++ 编译的代码可以与 C 代码链接
3. 用于跨语言调用接口

### Q6: ARM Cortex-M 的中断向量表是什么？如何重定向？

**答**：
- 中断向量表是函数指针数组，放在 FLASH 起始地址
- 每个条目 4 字节：第一个是 MSP 初始值，之后是中断处理函数
- 通过 SCB->VTOR 寄存器重定向：
```c
SCB->VTOR = 0x08020000;  // 重定向到 APP 区域
```

### Q7: 跨区调用 (APP → TFLM_FRAME) 是如何实现的？

**答**：
1. 链接脚本通过 `*libtflmicro.a:*(*.text*)` 强制 TFLM 代码分配到 0x08060000
2. APP 通过 `extern "C"` 接口调用，这些函数的符号地址就是 0x08060000+
3. 链接器生成绝对跳转指令 (BL/BLX)
4. Cortex-M 支持统一地址空间，可以直接跳转到任意 FLASH 地址

### Q8: --whole-archive 是什么？为什么要用它？

**答**：强制链接器提取静态库中的所有目标文件，而不是只提取被引用的。

```
不用 --whole-archive：
链接器只提取被引用的 .o 文件
→ 部分 .text 段不会被提取
→ *libtflmicro.a:*(*.text*) 匹配不到这些段

使用 --whole-archive：
强制提取所有 .o 文件
→ 所有 .text 段都被提取
→ 链接脚本可以正确匹配和分配
```

### Q9: 嵌入式为什么要用 placement new？

**答**：嵌入式系统通常禁用动态内存分配 (malloc/new)。

```
placement new:
  new (buffer) Class(args)
  
  - 不需要动态分配内存
  - 对象直接构造在预分配的缓冲区中
  - 避免了 heap 碎片化和不确定性
  - 适合资源受限的嵌入式系统
```

### Q10: 如果要实现 TFLM_FRAME 独立 OTA，怎么做？

**答**：常见方案：
1. **Dual-bank Flash**：TFLM_FRAME 和 APP 分别在不同 bank，通过 BOOT 引脚切换
2. **External Flash**：TFLM_FRAME 放在 SPI Flash，启动时加载到 RAM
3. **XIP Flash**：使用支持 XIP 的 QSPI Flash，可以直接执行
4. **Bootloader 升级**：Bootloader 识别 TFLM_FRAME 升级包，独立擦写该区域

---

## 10. 调试与验证

### 10.1 查看符号地址

```bash
# nm 工具
arm-none-eabi-nm wand.elf | grep GestureInference

# addr2line (地址转源码)
arm-none-eabi-addr2line -e wand.elf 0x08067ad8

# objdump 反汇编
arm-none-eabi-objdump -d wand.elf | grep -A10 0x08067ad8
```

### 10.2 查看段大小

```bash
arm-none-eabi-size wand.elf

# 输出示例：
#    text    data     bss     dec     hex filename
#  119288    1236    1024  121548   0x1db8c wand.elf
```

### 10.3 验证内存分布

```bash
# TFLM_FRAME 中的符号数 (应该很多)
grep "0x0806" wand.map | grep "libtflmicro" | wc -l

# FLASH 中漏网的 TFLM 代码 (应该接近 0)
grep "0x0802" wand.map | grep "libtflmicro" | wc -l
```

### 10.4 GDB 调试

```bash
# 启动 GDB
arm-none-eabi-gdb wand.elf

# 断点在 TFLM 函数
(gdb) break *0x08067ad8
(gdb) continue

# 查看寄存器
(gdb) info registers

# 内存查看
(gdb) x/16x 0x08060000  # 查看 TFLM_FRAME 起始
(gdb) x/16x 0x08010000  # 查看 WEIGHTS 起始
```

---

## 附录：关键文件清单

| 文件路径 | 作用 | 关键内容 |
|----------|------|----------|
| `os/app/wand/board_config/f407/linker/STM32F407XX_FLASH.ld` | 链接脚本 | MEMORY 定义、.tflm_text 规则 |
| `Driver/tflm_Cortex_M4/CmakeLists.txt` | TFLM 库构建 | -fPIC、--whole-archive |
| `os/app/wand/CMakeLists.txt` | APP 构建 | 链接 tflmicro、链接脚本 |
| `os/app/wand/AI/src/AI_process.cc` | AI 接口实现 | extern "C"、TFLM_FRAME_SECTION |
| `os/app/wand/AI/inc/AI_process.h` | AI 接口头文件 | C 接口定义 |
| `os/app/wand/AI/inc/model_data.h` | 模型数据 | WEIGHT_MEM 宏 |
| `out/STM32F407xx/app/cmake_build/wand.map` | 链接映射 | 符号地址分布 |
| `out/STM32F407xx/app/cmake_build/wand.elf` | 可执行文件 | 最终固件 |

---

**文档版本**：v2.0  
**更新时间**：2026-04-21  
**作者**：AI Assistant
