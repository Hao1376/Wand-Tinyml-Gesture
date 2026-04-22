### 经测试

使用GCC10版本会出现windows字符串不够长导致被截断出现错误，同时该版本性能不佳，会出现从C到C++的编译过程中出现大量卡顿，极易死机，作者后续使用arm-gnu-toolchain-15.2.rel1-mingw-w64-i686-arm-none-eabi进行编译！！！

- 若更改之后依旧出现编译不通过的情况，如

```
FAILED: [code=1] Driver/tflm_Cortex_M4/CMakeFiles/tflmicro.dir/tensorflow/lite/micro/kernels/logical_common.cc.obj
C:\PROGRA~2\GNUARM~1\102021~1.10\bin\AR10B2~1.EXE -DSTM32F407xx -DUSE_HAL_DRIVER -IC:/Users/shark/Desktop/Project/Driver/tflm_Cortex_M4 -IC:/Users/shark/Desktop/Project/Driver/tflm_Cortex_M4/tensorflow -IC:/Users/shark/Desktop/Project/Driver/tflm_Cortex_M4/third_party -IC:/Users/shark/Desktop/Project/Driver/tflm_Cortex_M4/third_party/ruy -IC:/Users/shark/Desktop/Project/Driver/tflm_Cortex_M4/third_party/cmsis_nn/Include -IC:/Users/shark/Desktop/Project/Driver/tflm_Cortex_M4/third_party/flatbuffers/include -IC:/Users/shark/Desktop/Project/Driver/tflm_Cortex_M4/third_party/gemmlowp -IC:/Users/shark/Desktop/Project/Driver/tflm_Cortex_M4/third_party/kissfft -IC:/Users/shark/Desktop/Project/Driver/tflm_Cortex_M4/signal -IC:/Users/shark/Desktop/Project/Driver/Hal/CMSIS/Include -IC:/Users/shark/Desktop/Project/Driver/Hal/CMSIS/Device/ST/STM32F4xx/Include -IC:/Users/shark/Desktop/Project/Driver/Hal/Inc -IC:/Users/shark/Desktop/Project/Driver/Hal/Inc/Legacy -IC:/Users/shark/Desktop/Project/Driver/Hal/CMSIS/Include/m-profile -IC:/Users/shark/Desktop/Project/os/app/wand/board_config -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -Wall -fdata-sections -ffunction-sections -fno-rtti -fno-exceptions -fno-threadsafe-statics -O0 -g3 -std=gnu++11 -DTF_LITE_STATIC_MEMORY -DTFLITE_CORRECT_SIZE_DETECTION -Wno-unused-function -MD -MT Driver/tflm_Cortex_M4/CMakeFiles/tflmicro.dir/tensorflow/lite/micro/kernels/logical_common.cc.obj -MF Driver\tflm_Cortex_M4\CMakeFiles\tflmicro.dir\tensorflow\lite\micro\kernels\logical_common.cc.obj.d -o Driver/tflm_Cortex_M4/CMakeFiles/tflmicro.dir/tensorflow/lite/micro/kernels/logical_common.cc.obj -c C:/Users/shark/Desktop/Project/Driver/tflm_Cortex_M4/tensorflow/lite/micro/kernels/logical_common.cc
In file included from c:\progra~2\gnuarm~1\102021~1.10\arm-none-eabi\include\c++\10.3.1\cstring:42,
                 from C:/Users/shark/Desktop/Project/Driver/tflm_Cortex_M4/tensorflow/lite/kernels/internal/runtime_shape.h:18,
                 from C:/Users/shark/Desktop/Project/Driver/tflm_Cortex_M4/tensorflow/lite/kernels/internal/common.h:23,
                 from C:/Users/shark/Desktop/Project/Driver/tflm_Cortex_M4/tensorflow/lite/kernels/internal/reference/binary_function.h:18,
                 from C:/Users/shark/Desktop/Project/Driver/tflm_Cortex_M4/tensorflow/lite/micro/kernels/logical_common.cc:16:
c:\progra~2\gnuarm~1\102021~1.10\arm-none-eabi\include\string.h:24:10: error: c:\progra~2\gnuarm~1\102021~1.10\arm-none-eabi\include\strings.h: Invalid argument
   24 | #include <strings.h>
      |          ^~~~~~~~~~~
[837/1055] Building CXX object Driver/tflm_Cortex_M4/CMakeFiles/tflmicro.dir/tensorflow/lite/micro/kernels/split_v.cc.obj
ninja: build stopped: subcommand failed.
```

出现这样的情况，那么，HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Control\FileSystem在右侧找到名为 LongPathsEnabled 的项（如果没有就新建一个 DWORD (32位) 值），将其数值数据修改为 1。
