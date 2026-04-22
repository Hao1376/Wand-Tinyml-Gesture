# TFLM AllocateTensors() 调试报告

**日期**: 2026-04-22  
**平台**: STM32F407VET6 (Cortex-M4) + FreeRTOS + TFLM  
**工具**: arm-none-eabi-gcc 15.2.1 + CMake + Ninja + SEGGER Ozone

---

## 问题描述

`GestureInference_Init()` 调用 `AllocateTensors()` 时返回 `kTfLiteError` (status=1)，串口打印 "Arena may be too small"，但实际上 Arena 有 107KB 远超模型需求。

---

## 调试过程

### 第一阶段：排除 Arena 大小问题

**现象**: `arena_used_bytes` 在失败时仅为 1340 字节，而 Arena 大小为 107KB。  
**结论**: Arena 大小不是问题。1340 字节只是 `MicroAllocator` + `GreedyMemoryPlanner` 的固定开销。失败发生在 TFLM 内部逻辑，而非内存不足。

### 第二阶段：CCMRAM 可靠性验证

**背景**: 用户曾尝试将 `ucHeap` (FreeRTOS heap) 放入 CCMRAM (`0x10000000`)。  
**现象**: 将 `s_tensor_arena` 放入 CCMRAM 后同样失败，arena_used_bytes=1368。  
**结论**: 与 CCMRAM 无关，RAM 中同样失败。

### 第三阶段：诊断 TFLM 内部错误（关键突破）

TFLM 的 `MicroPrintf` 默认不输出到串口（`debug_log_callback` 为 null），所有内部错误信息被静默丢弃，导致无法定位失败原因。

**修复**: 注册 `RegisterDebugLogCallback` 回调，将 `MicroPrintf` 重定向到 `printf`，暴露了真正的错误：

```
Couldn't register builtin op #22, resolver size is too small (6).
Didn't find op for builtin opcode 'RESHAPE'
```

### 第四阶段：定位根因

发现 **三个叠加问题**，全部修复后才成功：

---

## 修复清单

### 修复 1：TFLM 缺少 EXPAND_DIMS 算子

**文件**: `Driver/tflm_Cortex_M4/CmakeLists.txt`  
**问题**: `expand_dims.cc` 在编译排除列表中，导致 `libtflmicro.a` 不包含该算子。  
**现象**: `undefined reference to 'tflite::Register_EXPAND_DIMS()'` 链接错误。  
**修复**: 从排除列表中移除 `expand_dims.cc`。

```diff
  # 形状操作（Reshape, ExpandDims 已保留）
  "shape\\.cc$"
  "squeeze\\.cc$"
- "expand_dims\\.cc$"
  "depth_to_space\\.cc$"
```

**教训**: 模型导出时新增了 `EXPAND_DIMS` 算子（TensorFlow 对 1D 数据做 `(batch, 7)` → `(batch, 1, 7)` 的维度扩展），但 TFLM 编译配置未同步更新。每次重新导出模型后，都应对比模型的 `operator_codes` 列表和 TFLM 编译排除列表。

### 修复 2：AI_process.cc 漏注册算子 + 模板参数过小

**文件**: `os/app/wand/AI/src/AI_process.cc`  
**问题**: 
1. 模型使用了 `EXPAND_DIMS` 算子，但 `s_resolver` 没有调用 `AddExpandDims()`。
2. 修复后注册了 7 个算子，但模板参数 `MicroMutableOpResolver<6>` 只允许 6 个，第 7 个 `AddReshape()` 注册失败。

**修复**:
```diff
  static tflite::MicroMutableOpResolver<6> s_resolver;
+ static tflite::MicroMutableOpResolver<7> s_resolver;

  s_resolver.AddConv2D();
  s_resolver.AddMaxPool2D();
  s_resolver.AddMean();
  s_resolver.AddFullyConnected();
  s_resolver.AddSoftmax();
- s_resolver.AddQuantize();
- s_resolver.AddDequantize();
  s_resolver.AddReshape();
+ s_resolver.AddExpandDims();
```

**最终注册的 7 个算子**: `EXPAND_DIMS, CONV_2D, RESHAPE, MAX_POOL_2D, MEAN, FULLY_CONNECTED, SOFTMAX`  
**移除的 2 个多余算子**: `QUANTIZE, DEQUANTIZE`（模型未使用）

**教训**: `MicroMutableOpResolver<N>` 的模板参数 N 必须 >= 实际注册的算子数量，否则溢出的算子会被静默忽略，后续运行时才报 "Didn't find op"。

### 修复 3：GESTURE_WINDOW_SIZE 与模型不匹配

**文件**: `os/app/wand/AI/inc/AI_process.h`  
**问题**: `GESTURE_WINDOW_SIZE` 定义为 150，但模型实际输入 shape 为 `(1, 100, 7)`。  
**现象**: `AllocateTensors()` 成功后，shape 验证失败。

```diff
- #define GESTURE_WINDOW_SIZE 150 /* 输入帧数 */
+ #define GESTURE_WINDOW_SIZE 100 /* 输入帧数（匹配模型 shape [1,100,7]）*/
```

---

## 附带修复：LD 脚本 .ccmram 段问题

**文件**: `os/app/wand/board_config/f407/linker/STM32F407XX_FLASH.ld`  
**问题**: 
1. `.ccmram` 段在 `.data` 段之前定义，`_sidata = LOADADDR(.ccmram)` 覆盖了后续的 `_sidata` 定义。
2. 启动文件用 `_sidata` 做 `.data` 的 Flash → RAM 复制，地址错误会导致启动崩溃。

**修复**: 
- `_sidata` 改为 `LOADADDR(.data)`（指向正确的 .data 段加载地址）。
- `.ccmram` 段移到 `.data` 之后，并使用 `NOLOAD`（零初始化变量不需要 Flash 加载空间）。
- `ucHeap` 从 CCMRAM 移回 `.bss`（CCMRAM 仅 64KB，留给可能需要的场景）。

```diff
- /* CCM-RAM section */
- .ccmram : { ... } >CCMRAM AT> FLASH
- _sidata = LOADADDR(.ccmram);

  /* Initialized data sections goes into RAM */
  .data : { ... } >RAM AT> FLASH
+ _sidata = LOADADDR(.data);

+ /* CCM-RAM section (NOLOAD) */
+ .ccmram (NOLOAD) : { ... } >CCMRAM
```

---

## 附带改进：TFLM DebugLog 回调注册

**文件**: `os/app/wand/AI/src/AI_process.cc`  
**改进**: 添加 `RegisterDebugLogCallback` 回调，将 TFLM 内部 `MicroPrintf` 输出重定向到串口。

```cpp
#include "tensorflow/lite/micro/cortex_m_generic/debug_log_callback.h"

static void tflm_debug_log_callback(const char *s) {
    printf("[TFLM] %s", s);
}

// 在 GestureInference_Init() 开头调用:
RegisterDebugLogCallback(tflm_debug_log_callback);
```

**作用**: TFLM 的 `MicroPrintf` 底层调用 `DebugLog`，但 `debug_log_callback` 默认为 null，所有错误信息被吞掉。注册回调后可以在串口看到 TFLM 内部错误（如算子缺失、parser 找不到、arena 分配失败等）。

**注意**: TFLM 有一个编译开关 `TF_LITE_STRIP_ERROR_STRINGS`，如果定义了该宏，`MicroPrintf` 会被替换为空操作，此时即使注册了回调也没有输出。确保该宏未定义。

---

## 最终结果

```
[TFLM] Model version=3, schema_version=3
[TFLM] Model operators: 7 total
[TFLM]   op[0] = EXPAND_DIMS (builtin_code=70, version=1)
[TFLM]   op[1] = CONV_2D (builtin_code=3, version=3)
[TFLM]   op[2] = RESHAPE (builtin_code=22, version=1)
[TFLM]   op[3] = MAX_POOL_2D (builtin_code=17, version=2)
[TFLM]   op[4] = MEAN (builtin_code=40, version=2)
[TFLM]   op[5] = FULLY_CONNECTED (builtin_code=9, version=4)
[TFLM]   op[6] = SOFTMAX (builtin_code=25, version=2)
[TFLM] Subgraph 0: 38 tensors, 19 operators
[TFLM] Init OK. Arena used: 6356 / 65536 bytes
[TFLM] Input  shape: [1, 100, 7], type=9
[TFLM] Output shape: [1, 3], type=9
```

- **Arena 实际使用: 6,356 字节**（之前误以为是 107KB 的问题）
- 模型 7 个算子全部正确注册
- 输入输出 shape 验证通过

---

## 修改文件汇总

| 文件 | 改动类型 | 说明 |
|------|---------|------|
| `Driver/tflm_Cortex_M4/CmakeLists.txt` | 修改 | 排除列表移除 `expand_dims.cc` |
| `os/app/wand/AI/src/AI_process.cc` | 修改 | 添加 `AddExpandDims()`，移除 `AddQuantize/Dequantize`，模板参数 8→7，添加 DebugLog 回调 |
| `os/app/wand/AI/inc/AI_process.h` | 修改 | `GESTURE_WINDOW_SIZE` 150→100 |
| `os/app/wand/board_config/f407/linker/STM32F407XX_FLASH.ld` | 修改 | 修复 `_sidata`、`.ccmram` 段顺序和属性 |
| `os/rtos/source/heap_4.c` | 修改 | `ucHeap` 移回默认 `.bss` 段，移除 `section(".ccmram")` |

---

## 经验总结

1. **TFLM `AllocateTensors()` 报 "arena too small" 不一定是真的太小** — 可能是算子注册失败、parser 缺失等，`arena_used_bytes` 远小于 Arena 总大小时一定不是内存问题。

2. **必须注册 `RegisterDebugLogCallback`** — TFLM 默认吞掉所有内部错误信息，不注册回调就像蒙眼调试。

3. **`MicroMutableOpResolver<N>` 模板参数 N 必须 >= 实际注册数** — 溢出的 `AddXxx()` 会静默失败，不编译报错不链接报错，只运行时报 "Didn't find op"。

4. **模型导出后必须核对 `operator_codes` 列表** — 新增算子要同时更新 TFLM 编译排除列表和应用层的 `AddXxx()` 注册。

5. **LD 脚本中 `_sidata` 必须指向 `.data` 的 LOADADDR** — 不能指向 `.ccmram` 或其他段，否则启动文件复制 `.data` 时会从错误地址读取。

6. **`GLOB_RECURSE` 在 CMake configure 阶段扫描** — 修改 TFLM CMakeLists.txt 的排除列表后，必须 `cmake --fresh` 或删 `.a` 强制重编，否则 `ninja` 不会感知文件列表变化。
