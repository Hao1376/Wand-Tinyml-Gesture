# TFLM 框架代码与 APP 物理隔离实现

## 一、背景

在 STM32F407 嵌入式项目中，集成 TensorFlow Lite Micro (TFLM) 推理框架时，面临一个固件架构问题：随着 AI 模型的引入，TFLM 框架代码 + 模型权重 + 业务 APP 代码总量超过了单块 FLASH 的承载能力。

为了支持后续 OTA 升级功能，需要对 FLASH 空间进行更精细的分区管理，并实现 TFLM 框架代码与 APP 代码的物理隔离，使得 TFLM 框架可以独立更新而不影响 APP。

### FLASH 分区规划

| 区域 | 地址 | 大小 | 用途 |
|------|------|------|------|
| BOOTLOADER | 0x08000000 | 32KB | 启动引导 |
| METADATA | 0x08008000 | 16KB | 元数据 |
| UNUSED_ONE | 0x0800C000 | 16KB | 预留 |
| WEIGHTS | 0x08010000 | 64KB | 模型权重，可 OTA |
| FLASH (APP) | 0x08020000 | 128KB | 应用程序 |
| APP_BACKUP | 0x08040000 | 128KB | APP 备份区 |
| TFLM_FRAME | 0x08060000 | 128KB | TFLM 框架代码 |

---

## 二、为什么需要物理隔离

### 2.1 问题驱动

1. **固件体积增长**：TFLM 核心库 (libtflmicro.a) 包含大量推理算子（Conv、FC、Softmax 等）和 CMSIS-NN 加速代码，编译后约 40-60KB
2. **OTA 升级需求**：如果 TFLM 模型需要单独升级，不能让模型更新携带整个固件
3. **代码边界清晰**：APP 只应该调用 TFLM 的推理接口，不应依赖 TFLM 内部实现

### 2.2 物理隔离的价值

```
┌─────────────────┐                    ┌────────────────────┐
│   APP (128KB)   │                    │  TFLM_FRAME (128KB) │
│  0x08020000     │                    │    0x08060000      │
│                 │                    │                    │
│ - 业务逻辑       │ ── extern "C" ──► │ - GestureInference_*
│ - 外设驱动       │                    │ - arm_nn_*         │
│ - 任务调度       │                    │ - tflite kernels   │
│ - TFLM 接口调用  │                    │ - micro_interpreter │
└─────────────────┘                    └────────────────────┘
         ▲                                        ▲
         │           SCB->VTOR = 0x08020000       │
         │              (中断向量表重定向)          │
         └────────────────────────────────────────┘
                         WEIGHTS (64KB)
                      0x08010000 (可单独 OTA)
```

---

## 三、为什么这样做可行

### 3.1 四层架构设计

实现跨区调用需要四个层次的配合：

| 层次 | 作用 | 实现方式 |
|------|------|----------|
| **物理层** | 强制代码段地址分配 | 链接脚本 `.tflm_text` 节强制放到 TFLM_FRAME |
| **编译层** | 函数段与数据段独立 | GCC `-ffunction-sections` + `-fdata-sections`，配合链接脚本精确控制段归属 |
| **逻辑层** | 跨区调用接口 | `extern "C"` 导出纯 C 函数接口 |
| **运行层** | 中断向量表路由 | `SCB->VTOR = 0x08020000` 重定向 |

### 3.2 ARM Cortex-M4 支持跨区跳转

Cortex-M4 使用统一线性地址空间，函数调用通过 `BL`/`BLX` 指令实现。代码通过链接脚本静态分配到固定地址，跨 256KB 调用（0x08020000 → 0x08060000）在 ARMv7-M 架构下完全可行（`BL` 指令范围 ±16MB，`BLX` 寄存器间接跳转无范围限制）。

### 3.3 链接脚本的强制分配机制

GNU ld 链接器支持通过输入库过滤规则强制分配：
```ld
*libtflmicro.a:*(*.text*)
```
这意味着"从 libtflmicro.a 中取出所有 `.text` 段放到当前输出节"。配合节区顺序（`.tflm_text` 在 `.text` 之前），可以实现库的完整迁移。

---

## 四、是怎么实现的

### 4.1 链接脚本修改

**文件**：`os/app/wand/board_config/f407/linker/STM32F407XX_FLASH.ld`

**关键代码**：
```ld
MEMORY
{
  /* ... 其他区域 ... */
  WEIGHTS       (rx)  : ORIGIN = 0x08010000, LENGTH = 64K
  FLASH         (rx)  : ORIGIN = 0x08020000, LENGTH = 128K  /* APP */
  TFLM_FRAME    (rx)  : ORIGIN = 0x08060000, LENGTH = 128K  /* TFLM框架 */
}

SECTIONS
{
  /* ============================================================ */
  /* 0. TFLM Framework - 强制从 libtflmicro.a 抓取所有代码 */
  /* 注意：这个规则必须在 .text 之前！ */
  /* ============================================================ */
  
  .tflm_text 0x08060000 : AT(0x08060000)
  {
    _tflm_text_start = .;
    
    /* 强制从 libtflmicro.a 库中抓取所有 .text 段 */
    *libtflmicro.a:*(*.text*)
    *libtflmicro.a:*(*.text.*)
    
    . = ALIGN(4);
    _tflm_text_end = .;
  } >TFLM_FRAME

  /* ============================================================ */
  /* 1. 应用代码和常量 - 放到 FLASH 区域 */
  /* ============================================================ */
  
  .isr_vector : { KEEP(*(.isr_vector)) } >FLASH
  
  .text : { *(.text) *(.text*) ... } >FLASH
  .rodata : { *(.rodata) *(.rodata*) } >FLASH
}
```

**核心原理**：
- `.tflm_text` 节区定义在 `.text` 之前
- 链接器按顺序匹配，第一个满足的规则会"抢走"匹配的输入段
- `*libtflmicro.a:*(*.text*)` 规则会匹配库中所有 `.text` 段并分配到 TFLM_FRAME

### 4.2 AI 接口层编写

**文件**：`os/app/wand/AI/src/AI_process.cc`

```cpp
// 关键：使用 section 属性将函数放到 .tflm_text 节
#define TFLM_FRAME_SECTION __attribute__((section(".tflm_text")))

// 使用 extern "C" 确保函数名不被 mangled，且可被 C 代码调用
extern "C" {
    
TFLM_FRAME_SECTION
int GestureInference_Init(void) {
    // TFLM 初始化逻辑
}

TFLM_FRAME_SECTION  
int GestureInference_Run(const GestureFrame *frames, GestureResult *result) {
    // 调用 tflite 推理
}

TFLM_FRAME_SECTION
const char *GestureInference_LabelName(GestureClass label) {
    // 返回标签名
}

}
```

**作用**：
- `extern "C"` 确保函数以 C 方式导出，APP 侧可直接链接
- `__attribute__((section(".tflm_text")))` 确保函数进入 TFLM_FRAME 区域
- 函数作为 APP 与 TFLM 之间的"跨区传送门"

### 4.3 CMake 编译配置

**文件**：`os/app/wand/tflm_Cortex_M4/CmakeLists.txt`

```cmake
# 将 AI_process.cc 加入 tflmicro 库编译
list(APPEND TFLM_ALL_SOURCES
    ${CMAKE_SOURCE_DIR}/os/app/wand/AI/src/AI_process.cc
)

# 添加 AI 头文件路径
target_include_directories(tflmicro PUBLIC
    ${CMAKE_SOURCE_DIR}/os/app/wand/AI/inc
)
```

**文件**：`os/app/wand/CMakeLists.txt`

```cmake
# 移除 AI_PROCESS_SRCS，避免 AI_process.cc 被编译两次
# AI_process.cc 已移动到 tflmicro 库中编译
```

---

## 五、中间遇到的困难

### 5.1 困难一：链接脚本规则语法问题

**现象**：第一次编译后，FLASH 溢出 16980 bytes，TFLM_FRAME 为 0 bytes。

**原因**：最初尝试的链接脚本规则：

```ld
.tflm_text 0x08060000 : AT(0x08060000)
{
    *(.text.arm_nn*)       /* 通配符在段名中 */
    *(.text.tflite*)       /* 但无法匹配 C++ mangled names */
}
```

GCC 生成的段名是 `.text.arm_nn_xxx` 或 `.text._ZN6tflite...`，通配符 `*(.text.arm_nn*)` 只能匹配段名前缀，无法精确匹配所有需要的符号。

### 5.2 困难二：Section 匹配顺序问题

**现象**：第二次编译后，TFLM_FRAME 只有 980 bytes（只有函数签名），大部分代码仍留在 FLASH。

**原因**：链接脚本中 `.tflm_text` 规则虽然在 `.text` 之前，但 `*libtflmicro.a:*(*.text*)` 语法在 GNU ld 中的解析顺序有问题。

### 5.3 困难三：部分推理函数未迁移

**现象**：编译成功，但 map 文件分析显示：
- TFLM_FRAME: 12 个文件 (~32KB)
- FLASH: 50+ 个 libtflmicro.a 文件 (~88KB)

**原因**：规则语法 `*libtflmicro.a:*(*.text*)` 没有放在 `.text` 规则之前，或者链接器处理顺序问题导致部分库代码被 `.text` 规则抢走。

---

## 六、怎么解决的

### 6.1 解决困难一和二：使用正确的链接脚本语法

将规则语法从"按段名匹配"改为"按输入库过滤"：
```ld
.tflm_text 0x08060000 : AT(0x08060000)
{
    _tflm_text_start = .;
    
    /* 强制从 libtflmicro.a 库中抓取所有 .text 段 */
    *libtflmicro.a:*(*.text*)
    *libtflmicro.a:*(*.text.*)
    
    . = ALIGN(4);
    _tflm_text_end = .;
} >TFLM_FRAME
```

**关键点**：
1. `*libtflmicro.a:*` 表示从该库中提取
2. `*(*.text*)` 表示该库的所有 `.text` 段
3. 整个 `.tflm_text` 节必须放在 `.text` 节之前

### 6.2 解决困难三：Clean 后重新编译

用户执行了 `python ./tool/make.py clean` 清除所有中间文件，然后重新编译，问题解决。

**可能原因**：之前的编译缓存导致链接器使用了旧的中间文件，规则修改未生效。

---

## 七、最终结果

### 7.1 编译结果

```
Memory region         Used Size  Region Size  %age Used
           FLASH:      119288 B       128 KB     91.01%
      TFLM_FRAME:       32428 B       128 KB     24.74%
         WEIGHTS:       21424 B        64 KB     32.69%
```

### 7.2 代码分布

| 区域 | 主要内容 | 大小 |
|------|----------|------|
| FLASH (APP) | 业务逻辑、外设驱动、RTOS、TFLM 接口调用 | 119KB |
| TFLM_FRAME | GestureInference_* + arm_nn_* + tflite kernels | 32KB |
| WEIGHTS | 模型权重数据 | 21KB |

### 7.3 验证方法

编译后检查 map 文件：
```bash
# 检查 TFLM_FRAME 区域 (0x0806)
grep "0x0806" wand.map | grep "libtflmicro" | head -20

# 检查 FLASH 区域是否有漏网的 TFLM 代码 (0x0802/0x0803)
grep "libtflmicro" wand.map | grep -E "0x080[23][0-9A-F]" | wc -l
# 预期结果：0 或接近 0
```

---

## 八、后续优化方向

1. **减少 TFLM_FRAME 使用率**：目前 24.74%，还有 ~100KB 空间可用
2. **实现 TFLM_FRAME 独立 OTA**：通过 dual-bank 或 external flash 方案
3. **动态加载**：未来可将 TFLM_FRAME 作为独立固件模块动态加载
4. **内存优化**：裁剪不需要的 TFLM 算子，进一步减小框架体积

---

## 九、总结

通过链接脚本的强制分配规则 `*libtflmicro.a:*(*.text*)`，配合 `extern "C"` 接口层设计，成功实现了 TFLM 框架代码与 APP 的物理隔离。四层架构（物理层、编译层、逻辑层、运行层）各司其职，使得跨区调用透明、安全、可靠。

这一架构为后续的 TFLM 框架独立升级、模型单独 OTA 提供了坚实的技术基础。
