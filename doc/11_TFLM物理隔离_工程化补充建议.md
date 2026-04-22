# TFLM 物理隔离 — 工程化补充建议

> 以下 5 个关键点能让 TFLM 物理隔离方案从"理论可行"变成"工业级可靠"。

**现状**：文档里提到了 `*libtflmicro.a:*(*.text*)` 抢走了 TFLM 代码，但没提**剩下的垃圾**。
**问题**：你在 APP 里看到的 119KB 膨胀，大概率是因为 `printf` 和 `math.h` 的函数被"误伤"或者"连带"进来了。
**建议补充内容**：
在文档中加入**"依赖修剪"**章节。

- **现象**：TFLM 的某些量化函数（如 `quantization_util.cc`）调用了 `pow`, `log`, `exp`。虽然这些代码被抢到了 TFLM 区，但标准库 `libm.a` 可能会因为依赖关系，把一整套双精度浮点运算库链接进 APP 区。

- 对策

  ：

  - **强制裁剪**：在链接脚本中明确排除某些库，或者在编译 TFLM 时使用 `-fno-math-errno`。
  - **Printf 瘦身**：在 APP 的 CMake 中强制使用 `nano.specs`，并添加 `-u _printf_float`（如果必须用）或彻底禁用浮点打印。
  - **CMSIS-DSP 替代**：建议用 `arm_sqrt_f32` 替代标准库 `sqrtf`，体积能减小 90%。

### 2. 补充：C++ 全局构造函数（`.init_array`）的陷阱

**现状**：文档主要关注了 `.text`（代码段）。
**问题**：TFLM 是 C++ 写的，里面有很多全局对象（如 `tflite::MicroErrorReporter`）。这些对象的构造函数地址会被放在 `.init_array` 段。
**风险**：

- 如果链接脚本没处理 `.init_array`，这些构造函数可能还在 APP 区，或者根本没被执行。
- 如果 TFLM 的全局对象没构造就调用 `GestureInference_Init`，程序会直接 HardFault。
  **建议补充内容**：
  在链接脚本部分，补充对 `.init_array` 的处理：

```ld
/* 在 .tflm_text 之后，或者单独定义一个 .tflm_init 段 */
.tflm_init_array : {
    PROVIDE_HIDDEN (__init_array_start_tflm = .);
    KEEP (*(SORT_BY_INIT_PRIORITY(.init_array.tflm*))) /* 如果做了特殊分段 */
    KEEP (*(SORT_BY_INIT_PRIORITY(.init_array*)))      /* 或者统一处理 */
    PROVIDE_HIDDEN (__init_array_end_tflm = .);
} >TFLM_FRAME
```

- **并在 `main()` 启动代码中**：确保在调用 `GestureInference_Init` 之前，执行了 TFLM 区域的构造函数（通常启动文件 `startup_stm32.s` 里的 `SystemInit` 会调用 `__libc_init_array`，你需要确认它是否覆盖了 TFLM 的地址范围）。

### 3. 补充：只读数据（`.rodata`）的归属权

**现状**：文档里 `.tflm_text` 只抓了 `*.text*`。
**问题**：TFLM 里有很多 `const` 变量（比如算子的参数表、字符串字面量）。

- 默认情况下，`.rodata` 会跟着 `.text` 走吗？**不一定**。
- 如果 `.rodata` 留在了 APP 区（FLASH），会导致 APP 空间浪费，且 TFLM 访问跨区（虽然 Flash 都是线性的，影响不大，但不美观）。
  **建议补充内容**：
  修改链接脚本，把 `.rodata` 也抓过去：

```ld
.tflm_text 0x08060000 : AT(0x08060000)
{
    _tflm_text_start = .;
    *libtflmicro.a:*(*.text*)
    *libtflmicro.a:*(*.text.*)
    /* 补充：抓取只读数据 */
    *libtflmicro.a:*(*.rodata*)
    *libtflmicro.a:*(*.rodata.*)
    . = ALIGN(4);
    _tflm_text_end = .;
} >TFLM_FRAME
```

### 4. 补充：中断安全与临界区（FreeRTOS 场景）

**现状**：文档提到了 VTOR 重定向，但没提**中断并发**。
**场景**：你的 APP 运行在 FreeRTOS 上。

- 如果 TFLM 推理过程中（耗时几百毫秒），来了一个高优先级中断（比如 UART DMA 半传输）。
- 中断服务函数（ISR）会打断 TFLM 的执行。
- **风险**：TFLM 内部是否使用了静态缓冲区？ISR 里如果也调用了某些共享资源（比如串口打印），会不会导致 TFLM 的上下文被破坏？
  **建议补充内容**：
- **堆栈检查**：TFLM 推理时，使用的是**当前任务**的堆栈。确保调用 `GestureInference_Run` 的任务堆栈足够大（TFLM 需要几 KB 的堆栈空间用于递归或深层函数调用）。
- **中断锁**：建议在 `GestureInference_Run` 内部，对于关键计算部分，适当使用 `taskENTER_CRITICAL()` 或 `__disable_irq()`，防止高优先级中断频繁打断导致实时性下降（虽然通常不需要完全关中断，但要有这个意识）。

### 5. 补充：调试技巧（如何看"幽灵"符号）

**现状**：文档提到了 `grep` 和 `nm`。
**建议补充内容**：
增加一个**"如何分析 119KB APP"**的实战小节。

- **工具推荐**：推荐使用 `size` 命令或者 Python 脚本（如 `arm-none-eabi-size` 配合 `--format=SysV`）来生成 CSV，用 Excel 分析哪个 `.o` 文件最大。

- Map 文件搜索技巧

  ：

  - 搜索 `libm_a`：看是不是数学库占用了空间。
  - 搜索 `libc_a`：看是不是 `printf` 占用了空间。
  - 搜索 `.ARM.exidx`：C++ 异常展开表，如果不需要异常处理，可以用 `-fno-exceptions` 去掉，能省几 KB。

### 总结建议

你的文档已经完成了 **90%** 的工作（架构设计）。
剩下的 **10%**（工程优化）建议补充进去：

1. **链接脚本**：加上 `.rodata` 和 `.init_array` 的抓取。
2. **编译选项**：强调 `-fno-exceptions`, `-fno-rtti`, `-specs=nano.specs` 的使用。
3. **调试**：如何揪出 `libm` 和 `printf` 这些偷空间的贼。

加上这些，这就是一套无懈可击的嵌入式 AI 部署方案了！