# Wand —— 基于 STM32F407 的 TinyML 手势识别系统

一个运行在 STM32F407 上的端侧 AI 项目。

系统通过 MPU6050 采集运动数据，使用自实现的 7 状态扩展卡尔曼滤波器（EKF）进行姿态解算，再通过 TensorFlow Lite for Micro 部署的 INT8 CNN 模型完成手势识别，实现从传感器采集、模型训练到 MCU 推理部署的完整闭环。

## 项目特点

- TensorFlow Lite for Micro 部署
- 自实现 7 状态 EKF 姿态解算
- INT8 量化 CNN 推理
- A/B 双分区 OTA Bootloader
- 自定义 Flash 分区设计
- Linker Script 深度定制
- FreeRTOS 任务调度
- STOP 模式低功耗优化
- 完整训练与部署 Pipeline

---

## 硬件平台

MCU：

STM32F407VET6

- Cortex-M4F
- 主频 168MHz
- Flash 512KB
- RAM 128KB

传感器：

MPU6050 六轴 IMU

## 调试笔记

> [`01_bootloader_debug.md`](doc/01_bootloader_debug.md) — Bootloader 启动调试 · [`04_hardfault_debug.md`](doc/04_hardfault_debug.md) — HardFault 栈回溯分析 · [`05_tflm_flash_isolation.md`](doc/05_tflm_flash_isolation.md) — TFLM 代码段隔离 · [`07_tflm_allocate_tensors_debug.md`](doc/07_tflm_allocate_tensors_debug.md) — Tensor Arena 内存分配 · [`21_low_power_optimization.md`](doc/21_low_power_optimization.md) — STOP 低功耗调优

## 技术亮点

### TinyML 部署

- TensorFlow Lite for Micro
- 全 INT8 量化
- Tensor Arena 部署到 CCMRAM
- 算子按需注册
- 零动态内存分配

### OTA Bootloader

- A/B 双分区升级
- CRC32 校验
- Metadata 回滚
- 故障恢复固件

### Flash 架构设计

- Bootloader 独立分区
- AI 权重独立分区
- TFLM 引擎独立分区
- Metadata 环形日志

### 姿态解算

- 自实现 EKF
- 四元数姿态跟踪
- 陀螺仪零偏在线估计
- 100Hz 实时更新

### 低功耗优化

- STOP 模式
- Tickless Idle
- 唤醒恢复机制
- 实测约 100μA 休眠电流

---

## 资源占用

| 模块       | Flash         |
| ---------- | ------------- |
| Bootloader | 21KB          |
| Error Main | 12KB          |
| App        | 59KB          |
| TFLM       | 93KB          |
| Weights    | 21KB          |
| 总计       | 206KB / 512KB |

RAM：

56.6KB / 128KB

---

## 为什么做这个项目

这个项目的目标并不仅仅是实现一个手势识别 Demo。

更重要的是探索如何在资源受限的 MCU 平台上完成完整的 Edge AI 部署流程，包括：

- 数据采集
- 姿态估计
- 模型训练
- 模型量化
- MCU 推理部署
- OTA 升级
- 系统架构设计

尽可能接近真实产品开发流程，而不是单纯的算法验证。

## 目录

1. [Flash 分区 & 链接脚本](#1-flash-分区--链接脚本)
2. [A/B 双分区 Bootloader](#2-ab-双分区-bootloader)
3. [CMake 构建系统](#3-cmake-构建系统)
4. [TFLM 端侧推理部署](#4-tflm-端侧推理部署)
5. [7 态 EKF 姿态估计](#5-7-态-ekf-姿态估计)
6. [STOP 低功耗](#6-stop-低功耗)
7. [训练 Pipeline](#7-训练-pipeline)
8. [工程结构](#8-工程结构)
9. [构建](#9-构建)

---

## 1. Flash 分区 & 链接脚本

这块是花时间最多的部分，也是我觉得嵌入式最核心的能力之一。

### 分区设计

512KB Flash 拆成了 7 个区，每块有明确的职责：

```
0x08000000 ┌──────────────────┐
           │ Bootloader 32KB  │  一级引导，永远不动
0x08008000 ├──────────────────┤
           │ Metadata   16KB  │  OTA 元数据环形日志
0x0800C000 ├──────────────────┤
           │ Error_main 16KB  │  A/B 全挂时的兜底固件
0x08010000 ├──────────────────┤
           │ AI Weights 64KB  │  INT8 量化模型权重
0x08020000 ├──────────────────┤
           │ App A     128KB  │  主固件 A 区
0x08040000 ├──────────────────┤
           │ App B     128KB  │  主固件 B 区
0x08060000 ├──────────────────┤
           │ TFLM Frame 128KB │  TFLM 静态库隔离区
0x08080000 └──────────────────┘
```

设计上考虑了：

- **Bootloader 和 Error_main 只读、极小**（32KB + 16KB），烧一次基本不动。
- **双 APP 分区** 实现 A/B 无损 OTA，刷挂了自动回退。
- **TFLM 物理隔离到独立扇区**，不然 App 的 `.text` 超 128KB 撑爆单个扇区。
- **AI 权重独立分区**，可以单独升级模型文件，不用重新刷整个固件。
- **Metadata 环形日志**，多版本回溯，防止 metadata 损坏导致变砖。

### TFLM 代码段隔离 — EXCLUDE_FILE

TFLM 编译完的 `.text` 有 93KB，App 自身业务代码 59KB，加一起 152KB，超过单扇区 128KB。如果直接用默认链接脚本，TFLM 代码会被链接器塞进 APP_A 的 `.text` 里，那 APP_A 的 bin 文件就超过 128KB 了。

**解决思路**：自定义链接脚本，用 `EXCLUDE_FILE` 把 TFLM 静态库从主 `.text` 里踢出去，单独丢到 TFLM_FRAME 区。

```ld
/* f407_app_wand.ld — 关键片段 */

MEMORY
{
  APP_A         (rx) : ORIGIN = 0x08020000, LENGTH = 128K
  TFLM_FRAME    (rx) : ORIGIN = 0x08060000, LENGTH = 128K
  WEIGHTS       (rx) : ORIGIN = 0x08010000, LENGTH = 64K
  CCMRAM       (xrw) : ORIGIN = 0x10000000, LENGTH = 64K   /* 推理 arena */
  /* ... */
}

SECTIONS
{
    /* TFLM 整个库丢到独立扇区 */
    .tflm_text 0x08060000 : AT(0x08060000) {
        *libtflmicro.a:(.text .text.* .glue_7 .glue_7t)
    } >TFLM_FRAME

    .tflm_rodata : {
        *libtflmicro.a:(.rodata .rodata.* .constdata)
    } >TFLM_FRAME

    /* 主 .text 排除 TFLM */
    .text : {
        *(EXCLUDE_FILE(*libtflmicro.a) .text)
        *(EXCLUDE_FILE(*libtflmicro.a) .text*)
        /* ... */
    } >APP_A

    /* Tensor arena 放到 CCM RAM，64KB 零等待 */
    .ccmram (NOLOAD) : {
        *(.ccmram)
        *(.ccmram*)
    } >CCMRAM

    /* 模型权重放入独立 WEIGHTS 分区 */
    .Tensorflow_weights : {
        KEEP(*(.Tensorflow_weights))
    } >WEIGHTS
}
```

几个细节：

- **为啥 TFLM 代码段 `VMA == LMA`？** 因为 TFLM 是纯函数调用，不需要在 RAM 里跑。ARM 的 BL 指令跳转范围 ±16MB，0x08020000 的 App 跳到 0x08060000 完全够用，零开销直调。
- **为啥 CCM RAM 放 Tensor Arena？** CCM 是 Cortex-M4 专属的紧耦合内存，64KB，单周期访问。TFLM 推理时 arena 是读写最频繁的区域，放这里比放主 SRAM 快。
- **量化模型权重为啥单独分区？** 方便 OTA 时只升级模型不升级固件。用 `__attribute__((section(".Tensorflow_weights")))` 标记 C 数组，链接器自动丢到 0x08010000。

还有一个调试时踩的坑：链接脚本里 `DISCARD` 了 `libc.a`、`libm.a`、`libgcc.a`，因为用的是 nano.specs 的精简版，不 discard 的话会拿到标准库的 `_exit`、`_sbrk` 等符号导致链接冲突。

> 链接脚本：[`f407_app_wand.ld`](os/app/wand/board_config/f407/linker/f407_app_wand.ld)

---

## 2. A/B 双分区 Bootloader

裸机写的，不依赖任何 RTOS。启动流程：

```
上电 → 检查 App 是否主动请求 OTA（魔数）
    → 等 5 秒，看用户是否按键进入 OTA
    → 加载 metadata，校验 CRC32
    → 验证当前 active slot 的固件（向量表 + CRC32）
       ├── 有效 → 跳转运行
       └── 无效 → 切换到另一个 slot
                  ├── 有效 → 跳转运行
                  └── 无效 → 回溯 metadata 环形日志，找上一个版本的配置
                             ├── 找到 → 再试一次
                             └── 找不到 → 跳转 Error_main（显示"请 OTA"）
```

### 做了哪些防护

| 场景               | 怎么处理                                                           |
| ------------------ | ------------------------------------------------------------------ |
| **固件损坏**       | 向量表栈地址检查 + 复位向量范围检查 + 固件 CRC32 校验，三重验证    |
| **metadata 损坏**  | 环形日志存 N 份副本，当前损坏就回溯上一个                          |
| **OTA 中途断电**   | 先写 metadata 标记"正在升级"，写完后再更新；如果标记残留则重新 OTA |
| **OTA 无响应死锁** | 30s 无命令自动 NVIC_SystemReset()                                  |
| **所有固件都挂**   | 跳转 Error_main 最小系统，OLED 显示故障码，等待 OTA 救援           |
| **硬件级守护**     | IWDG 独立看门狗全程喂狗                                            |

### 三种进入 OTA 的方式

1. App 在 RESERVED_RAM (`0x2001FC00`) 写入魔数 `0x4F544157`（"WATO"），然后软复位。
2. 上电 5 秒内按 PE4 按键。
3. Bootloader 检测所有固件都无效，自动进入。

### 传输协议

自定了一个简单的二进制命令协议，通过 UART1 传输。支持两种升级模式：

- **固件升级**：传输 `.bin` 文件，写入 APP_A 或 APP_B
- **权重升级**：传输量化模型 C 数组，写入 WEIGHTS 分区

> 源码：[`bootloader_main.c`](bootloader/Core/src/bootloader_main.c) · [`ota_core.c`](bootloader/Core/src/ota_core.c) · [`ota_app.c`](bootloader/Core/src/ota_app.c) · [`boot_jump.c`](bootloader/Core/src/boot_jump.c)

---

## 3. CMake 构建系统

整个项目用 CMake + Ninja 构建，支持四个目标平台的交叉编译。

### 构建目标

```
COMPILE_OPTION=bootloader      → 仅编译 Bootloader
COMPILE_OPTION=Error_main      → 仅编译 Error_main
COMPILE_OPTION=app             → 仅编译主应用 (FreeRTOS + TFLM)
COMPILE_OPTION=all             → 编译全部三个固件
```

### 工具链配置

`tool/cmake/arm-none-eabi-toolchain.cmake` 配置了完整的 ARM GCC 交叉编译链：

- `arm-none-eabi-gcc` 15.2.1
- `-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard`
- `--specs=nano.specs --specs=nosys.specs`
- 每个编译单元独立指定优化等级（TFLM 用 `-O2`，App 业务代码用 `-Os` 省空间，Bootloader 用 `-O0` 避免跳转地址问题）

### 构建产物自动合成为单一固件

`tool/Merge_bin.py` 读取链接脚本中的 MEMORY 定义，自动解析每个分区的 `ORIGIN` 和 `LENGTH`，将 `bootloader.bin`、`error_main.bin`、`app_wand.bin` 按地址拼成完整的 `firmware_full.bin`（正好 512KB）。烧录时一次搞定，不用分三次烧。

### 踩过的坑

- **中断向量表初始化失败**：首次 CMake 整合时，`stm32f4xx_it.c` 被编成了静态库，链接器不会从静态库中提取未被引用的符号（中断处理函数没有被显式调用），导致中断向量表里全是 stub。解决方法是把 `.s` 启动文件和 `.c` 中断文件都作为 OBJECT 库直接链接。
- **C++ 全局构造函数**：TFLM 是 C++，链接脚本必须保留 `.init_array` 和 `.fini_array` 段，不然全局对象的构造函数不会执行，运行时就崩了。

> 工具链配置：[`tool/cmake/`](tool/cmake/) · 构建脚本：[`tool/lunch.py`](tool/lunch.py) · [`tool/make.py`](tool/make.py) · 合并脚本：[`tool/Merge_bin.py`](tool/Merge_bin.py)

---

## 4. TFLM 端侧推理部署

### 模型结构

一个轻量 1D-CNN，输入是 EKF 输出的 150 帧 × 7 维特征（四元数 + 加速度），输出 3 分类：

```
Conv1D(16, 5) → MaxPool(2) → Conv1D(32, 3) → MaxPool(2) → Conv1D(64, 3) → GlobalAvgPool → Dense(32) → Softmax(3)
```

### INT8 全整数量化

用 TFLite Converter 做了 INT8 全整数量化（输入 int8、输出 int8），模型从 40KB 压缩到 21KB，精度损失不到 1%，推理速度翻倍。

```python
converter.optimizations = [tf.lite.Optimize.DEFAULT]
converter.representative_dataset = representative_dataset
converter.target_spec.supported_ops = [tf.lite.OpsSet.TFLITE_BUILTINS_INT8]
converter.inference_input_type = tf.int8
converter.inference_output_type = tf.int8
```

量化后的模型直接导出为 C 数组 (`model_data.h`)，用 `__attribute__((section(".Tensorflow_weights")))` 标记，链接器自动放入 WEIGHTS 分区。

### MCU 端推理

推理代码在 [`AI_process.cc`](os/app/wand/AI/src/AI_process.cc)，几个关键设计：

- **算子注册**：`MicroMutableOpResolver<7>`，只注册模型实际用到的 7 个算子，省了约 30KB 的算子库体积。
- **Tensor Arena 放在 CCM RAM**：`static uint8_t tensor_arena[kTensorArenaSize] __attribute__((section(".ccmram")));` — 64KB 零等待内存。
- **placement new**：`TfLiteRegistration* resolved = new (&g_resolver) MicroMutableOpResolver<7>();` — 在全局缓冲区上原地构造，不碰堆。
- **滑动窗口**：维护 150 帧的历史窗口，每次新来一帧 EKF 结果就推理一次。
- **C/C++ 混合**：TFLM 是 C++ API，用 `extern "C"` 导出给 C 侧（FreeRTOS 任务）调用。

---

## 5. 7 态 EKF 姿态估计

自写的扩展卡尔曼滤波器，状态向量 7 维：

```
x = [q0, q1, q2, q3, ωbx, ωby, ωbz]ᵀ
     └── 四元数姿态 ──┘  └── 陀螺仪零偏估计 ──┘
```

用陀螺仪做状态预测（四元数微分方程递推），加速度计做观测更新（重力方向对齐），在线估计并补偿陀螺仪零偏漂移。

整个过程用 CMSIS-DSP 矩阵库 + Cortex-M4F 硬件 FPU，100Hz 更新率。

**为什么不用 MPU6050 自带的 DMP？** DMP 是黑盒，没法调参。自己写才能理解每一步的物理含义，面试能讲清楚。

> 源码：[`ekf_imu.c`](os/app/wand/algorithm/src/ekf_imu.c) (525 行，中文注释)

---

## 6. STOP 低功耗

15 秒无操作后进入 STOP 模式，电流从 ~50mA 降到 ~100µA（实测）。

```c
void vApplicationIdleHook(void) {
    if (idle_time < 15000) return;

    // 坑1: SysTick PENDSTSET 会导致 WFI 立即返回
    SysTick->CTRL &= ~SysTick_CTRL_ENABLE_Msk;
    SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk;

    // 坑2: 浮空 GPIO 会虚假唤醒 → 全部拉到 Analog
    LowPower_PrepareGPIO();

    // 坑3: NVIC 必须全量保存/恢复
    HAL_PWR_EnterSTOPMode(PWR_LOWPOWERREGULATOR_ON, PWR_STOPENTRY_WFI);

    // 唤醒恢复链
    SystemClock_Config();       // PLL 重建
    Reset_Task();               // 外设重建
    SEGGER_SYSVIEW_Conf();      // J-Link 重连
}
```

这三个坑当时调了好几天才搞明白：

1. FreeRTOS 的 Tickless Idle 模式下 SysTick 在进入低功耗前会设置 `PENDSTSET` 位，不清掉的话 WFI 立即被唤醒。
2. STM32F4 的 STOP 模式会把所有 GPIO 切到高阻态，引脚浮空会被电磁干扰触发 EXTI 线。解决方法是在 STOP 前把所有不用的引脚全切到 Analog 模式。
3. STOP 唤醒后 PLL 停掉了，HCLK 切回了 HSI（16MHz），必须重新初始化时钟树。外设状态也会丢，要逐个重建。

> 源码：[`task_idle_stop.c`](os/app/wand/Task/src/task_idle_stop.c)

---

## 7. 训练 Pipeline

```
MCU 串口采集 (100Hz, 7维)
       ↓
Python 数据清洗 + 增强（四元数噪声 + 随机时间偏移）
       ↓
1D-CNN 训练（早停 + 学习率衰减）
       ↓
TFLite INT8 量化 → C 数组导出
       ↓
烧录到 Flash WEIGHTS 分区
```

数据采集是用 Python 脚本通过串口读取 MCU 发送的 EKF 结果。采集了 3 类手势（画圈、方形、静止），每类 30 个样本，数据增强后扩到 270 个。

训练脚本：[`Train-V4.py`](os/app/wand/tool/Train_Tool/Tool/Train-V4.py) · 采集脚本：[`Serial_Data_Collect.py`](os/app/wand/tool/Train_Tool/Tool/Serial_Data_Collect.py)

---

## 8. 工程结构

```
Project/
├── bootloader/                 # 裸机 A/B OTA Bootloader
│   ├── Core/                   #   启动流程 / OTA 状态机 / 跳转逻辑
│   ├── Boot_config/            #   metadata 结构体 / 环形日志
│   └── driver/                 #   Flash 驱动 / 串口传输
├── Error_main/                 # 最小故障兜底（OLED 显示故障码）
├── doc/                        # 调试笔记 / 技术文档
├── os/
│   ├── rtos/                   # FreeRTOS 10.5.1 内核 (heap_4)
│   ├── SEGGER/                 # RTT + SystemView 调试探针
│   └── app/wand/
│       ├── AI/                 # TFLM 推理 (C++, 隔离到 .tflm_text)
│       ├── algorithm/          # 7 态 EKF (C + CMSIS-DSP)
│       ├── Task/               # FreeRTOS 任务
│       ├── device/             # MPU6050 / OLED / SPI Flash 驱动
│       ├── service/            # OTA 触发 / 日志
│       └── tool/Train_Tool/    # Python 训练脚本
├── Driver/
│   ├── Hal/                    # STM32F4 HAL
│   ├── CMSIS-DSP/              # 矩阵运算 / FFT
│   ├── FatFs/                  # FAT 文件系统
│   └── tflm_Cortex_M4/         # TFLM 预编译静态库
├── tool/                       # CMake 工具链 / 构建脚本 / 镜像合并
└── targets/                    # 板卡配置
```

FreeRTOS 任务架构：

```
KeyTask   (Pri 3) ──Queue──→ GestureTask (Pri 2) ──Queue──→ LedTask (Pri 1)
 按键/事件                    MPU6050→EKF→TFLM               LED 模式反馈
 Stack: 512B                  Stack: 4096B                  Stack: 256B
```

Flash & RAM 实际用量：

| 固件       | Flash 占用          | RAM                  |
| ---------- | ------------------- | -------------------- |
| Bootloader | 21 KB / 32 KB       | 3.2 KB               |
| Error_main | 12 KB / 16 KB       | 3.3 KB               |
| App (业务) | 59 KB / 128 KB      | 50 KB                |
| TFLM 引擎  | 93 KB / 128 KB      | —                    |
| AI Weights | 21 KB / 64 KB       | —                    |
| **总计**   | **206 KB / 512 KB** | **56.6 KB / 128 KB** |

---

## 9. 构建

环境：`arm-none-eabi-gcc` 15.2.1 + CMake 3.20+ + Ninja + Python 3.x

```bash
python tool/lunch.py f407          # 选择 STM32F407 板卡
python tool/make.py all            # 编译全部 → 自动生成 firmware_full.bin
```

烧录只需把 `out/f407/final_output/firmware_full.bin` 用 ST-Link 或 J-Link 一次性写入 Flash 基地址 `0x08000000` 即可。

---

## 调试工具

- **SEGGER RTT**：printf 不走串口，走 J-Link 的调试通道，不影响实时性。
- **SEGGER SystemView**：FreeRTOS 任务调度 + 中断时间线可视化。
- **VOFA+**：四元数姿态 3D 可视化（PC 端）。

---

## License

MIT

---

_Built on STM32F407 — 206KB Flash / 56KB RAM_
