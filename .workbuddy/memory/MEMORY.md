# 项目长期记忆

## 项目架构
- **平台**: STM32F407VET6 (512K Flash, 128K RAM)
- **工具链**: arm-none-eabi-gcc 15.2.1 + CMake + SEGGER Ozone
- **架构**: FreeRTOS + TFLM (TensorFlow Lite Micro)
- **分区布局**:
  - 0x08000000 BOOTLOADER 32K
  - 0x08008000 METADATA 16K
  - 0x0800C000 UNUSED_ONE 16K
  - 0x08010000 WEIGHTS 64K (TFLite 模型权重)
  - 0x08020000 FLASH(APP) 128K
  - 0x08040000 APP_BACKUP 128K
  - 0x08060000 TFLM_FRAME 128K

## 用户习惯
- 使用 **SEGGER Ozone** 调试，不用 J-Link Commander
- 风格直接，不喜欢绕弯子排查，要直接告诉他怎么做
- 偏好中文交流，详细教学式解释

## RAM 使用 (2026-04-22)
- .data: 0x20000000 ~ 0x2000039C (924 bytes)
- .bss:  0x200003A0 ~ 0x2001943C (~100KB!)  ← 非常大
- FreeRTOS heap: configTOTAL_HEAP_SIZE = 30KB (紧跟在 _ebss 后)
- MSP 栈: _sstack=0x2001EC00, _estack=0x2001FC00 (4KB)

## 调试经验
- Ozone Download wand.elf 后自动从 Reset_Handler 启动，不需要 bootloader
- Ozone 命令窗口语法: `w4` 写 32-bit, `r4` 读 32-bit, `exec go` 执行
- `setpc` 不是 Ozone 命令，要用 `w4 PC 0x...`
- 不要全擦 sectors 4-7！WEIGHTS 在 sector 4 (0x08010000)
- APP .text 最大到 0x0802B984, TFLM_FRAME 从 0x08060000 开始

## 已修复问题
1. **configENABLE_FPU = 0 → 1**: 编译用 -mfloat-abi=hard 生成 VFP 指令但 FPU 没启用 → NOCP fault
2. **SystemInit FPU**: 去掉 __FPU_USED 条件，只要 __FPU_PRESENT 就启用 FPU
3. **GestureTask 栈**: 从 128*10 (5KB) 加大到 256*10 (10KB)
4. **_Min_Stack_Size**: 统一为 0x1000 (4KB)
5. **LD 重复定义**: 删掉第一份重复的 ENTRY/MEMORY 块

## 已修复问题 (2026-04-22 续)
6. **LD 脚本缺少 .init_array 段（两层问题）**:
   - 第一层：LD 脚本没有 `.init_array` output section → 链接器 Discard 了 AI_process.cc 的构造函数注册
   - 第二层：加了 `.init_array` 但用了错误符号名 `_sinit`/`_einit` → `__libc_init_array` 需要 `__init_array_start`/`__init_array_end` → 解析为 0 → 遍历空范围
   - 修复：`PROVIDE(__init_array_start = .)` + `PROVIDE(__init_array_end = .)` + KEEP
   - 教训：GCC `crt0.o` 的 `__libc_init_array` 依赖 `__init_array_start`/`__init_array_end`，不能用自定义符号名
7. **Ozone 调试经验**:
   - `setpc` 不是 Ozone 命令，要用 `w4 PC 0x...`
   - Ozone Download wand.elf 后自动从 Reset_Handler 启动，不需要手动 setpc
   - Ozone Step Into 跨 Flash bank 时可能显示错误的 PC（实际断点证实跳转正确）
   - 用 `break.Set 0x地址` 在 Ozone Command 窗口设断点

## 当前状态 (2026-04-22)
- FPU 已修复启用 ✅
- .init_array 段已正确添加（符号名修正）✅
- s_resolver 构造函数正常执行，APP 成功启动 ✅
- TFLM AllocateTensors() 成功，Arena 实际仅用 6,356 / 65,536 bytes ✅
- 调试文档: doc/STM32F407_HardFault_Debug_Guide.md + doc/TFLM_AllocateTensors_Debug_Report.md

## TFLM 调试经验 (2026-04-22)
- TFLM `MicroPrintf` 默认不输出！必须调 `RegisterDebugLogCallback()` 注册回调才能看到内部错误
- `MicroMutableOpResolver<N>` 模板 N 必须 >= 实际注册数，溢出静默失败
- `AllocateTensors()` 报 "arena too small" 不一定是内存问题，看 `arena_used_bytes` 远小于总大小时一定是别的原因
- 修改 TFLM CMakeLists.txt 排除列表后必须 `cmake --fresh` 重编（GLOB_RECURSE 是 configure 阶段扫描）
- 模型实际用到 7 个算子: EXPAND_DIMS, CONV_2D, RESHAPE, MAX_POOL_2D, MEAN, FULLY_CONNECTED, SOFTMAX
- 模型输入 shape=(1, 100, 7) int8, 输出 shape=(1, 3) int8, Arena 实际需 6,356 bytes
