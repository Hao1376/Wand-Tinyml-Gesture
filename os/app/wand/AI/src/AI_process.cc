/**
 * @file    gesture_inference.cc
 * @brief   手势识别推理实现 (TFLM INT8)
 * @platform STM32F407VET6 (Cortex-M4 FPU) + TFLM + CMSIS-NN
 *
 * 模型输入:  int8  shape=(1, 150, 7)
 * 模型输出:  int8  shape=(1, 3)
 *
 * 使用方法:
 *   1. 把 model_data.h (Python 脚本生成) 放到同目录
 *   2. GestureInference_Init() 初始化一次
 *   3. 每次喂入 100 帧 GestureFrame → GestureInference_Run()
 */

#include "AI_process.h"

#include "model_data.h" /* gesture_model_tflite[] + gesture_model_tflite_len */
#include "tensorflow/lite/micro/cortex_m_generic/debug_log_callback.h"
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/micro/micro_mutable_op_resolver.h"
#include "tensorflow/lite/micro/system_setup.h"
#include "tensorflow/lite/schema/schema_generated.h"
#include <new>
#include <string.h> /* memset */

/* 注册 TFLM DebugLog 回调，让 MicroPrintf 输出到串口 */
static void tflm_debug_log_callback(const char *s) {
    printf("[TFLM] %s", s);
}



/*
 * Arena 大小：模型很小，实际约需 20-30KB
 * 64KB 够用（arena_used_bytes 失败时只用了 1340 字节说明问题不在大小）
 */
#define TENSOR_ARENA_SIZE (64 * 1024)


/* TensorFlow Lite for Microcontrollers在启用 CMSIS-NN 或 MVE 优化时，明确要求 tensor arena 至少 16 字节对齐，放在CCMRAM加快 */
static uint8_t s_tensor_arena[TENSOR_ARENA_SIZE] __attribute__((aligned(16)))__attribute__((section(".ccmram")));

/* 模型对象 */
static const tflite::Model *s_model = nullptr;

/* 算子解析器
 * 模板参数 = 注册算子数量
 * 本模型用到 7 个: EXPAND_DIMS, CONV_2D, RESHAPE, MAX_POOL_2D, MEAN,FULLY_CONNECTED, SOFTMAX
 */
static tflite::MicroMutableOpResolver<7> s_resolver ;

/* 解释器 */
static tflite::MicroInterpreter *s_interpreter = nullptr;

/* 解释器内存（避免动态分配）*/
static uint8_t s_interpreter_buf[sizeof(tflite::MicroInterpreter)] __attribute__((aligned(16)));

/* 初始化标志 */
static int s_initialized = 0;

// int8反向量化成float
static inline float dequantize_int8(int8_t val, float scale,int32_t zero_point) 
{
    return scale * (float)((int32_t)val - zero_point);
}



/*这里要 extern C*/
/*主要是暴露接口给主程序，这边具体的CPP实现方法被封装在另一份内存空间，实现硬链接,详见LD文件！！！*/
/*都强制放到.tflm_text section*/
extern "C" {

#define TFLM_FRAME_SECTION __attribute__((section(".tflm_text")))

TFLM_FRAME_SECTION int GestureInference_Init(void)
{
    if (s_initialized)
    {
         return 0; 
    }

    /* 0. 注册 TFLM debug log 回调，让 MicroPrintf 输出到串口  */
    RegisterDebugLogCallback(tflm_debug_log_callback);

    /* 1. 加载模型 FlatBuffer */
    s_model = tflite::GetModel(gesture_model_tflite);

    /* 2. 注册算子（要把.tflite放到网页里去解析看看需要什么，需要7个s_resolver就要改成7）*/
    /*具体在micro_mutable_op_resolver.h */
    s_resolver.AddExpandDims();
    s_resolver.AddConv2D();
    s_resolver.AddMaxPool2D();
    s_resolver.AddMean();
    s_resolver.AddFullyConnected();
    s_resolver.AddSoftmax();
    s_resolver.AddReshape();

    /* 3. 创建解释器（placement new，不用 heap）*/
    s_interpreter = new (s_interpreter_buf) tflite::MicroInterpreter(s_model, s_resolver, s_tensor_arena, TENSOR_ARENA_SIZE);

    /* 5. 分配张量内存 */
    TfLiteStatus status = s_interpreter->AllocateTensors();
    if (status != kTfLiteOk) {
        printf("[TFLM] AllocateTensors() failed! status=%d\r\n", (int)status);
        printf("[TFLM] Arena ptr=%p size=%u\r\n", s_tensor_arena, (unsigned)TENSOR_ARENA_SIZE);
        printf("[TFLM] arena_used_bytes (may be invalid): %u\r\n",
            (unsigned)s_interpreter->arena_used_bytes());
        printf("[TFLM] Try increasing TENSOR_ARENA_SIZE (current: %d bytes)\r\n",
            TENSOR_ARENA_SIZE);
        return -1;
    }

  /* 6. 打印 Arena 使用量（调试用）*/
  printf("[TFLM] Init OK. Arena used: %u / %u bytes\r\n",
         (unsigned)s_interpreter->arena_used_bytes(),
         (unsigned)TENSOR_ARENA_SIZE);

  /* 7. 验证输入输出 shape */
  TfLiteTensor *input = s_interpreter->input(0);
  TfLiteTensor *output = s_interpreter->output(0);

  printf("[TFLM] Input  shape: [%d, %d, %d], type=%d\r\n", input->dims->data[0],
         input->dims->data[1], input->dims->data[2], input->type);
  printf("[TFLM] Output shape: [%d, %d], type=%d\r\n", output->dims->data[0],
         output->dims->data[1], output->type);

  /* 期望: input shape=(1,150,7) */
  if (input->dims->data[1] != GESTURE_WINDOW_SIZE ||
      input->dims->data[2] != GESTURE_INPUT_DIM || input->type != kTfLiteInt8) {
    printf("[TFLM] Input tensor shape/type mismatch!\r\n");
    return -1;
  }

  s_initialized = 1;
  return 0;
}

/* GestureInference_Run - 强制放到 .tflm_text section */
TFLM_FRAME_SECTION int GestureInference_Run(const GestureFrame *frames,
                                            GestureResult *result)
    {
  if (!s_initialized || frames == nullptr || result == nullptr)
    {
    return -1;
  }

  /* ---- 1. 获取输入张量指针和量化参数 ---- */
  TfLiteTensor *input_tensor = s_interpreter->input(0);
  int8_t *input_data = input_tensor->data.int8;
  float input_scale = input_tensor->params.scale;
  int32_t input_zero_point = input_tensor->params.zero_point;

  /* ---- 2. 将 float 帧数据量化为 INT8 并写入张量 ---- */
  for (int t = 0; t < GESTURE_WINDOW_SIZE; t++) {
    float raw[GESTURE_INPUT_DIM] = {frames[t].qw, frames[t].qx, frames[t].qy,
                                    frames[t].qz, frames[t].ax, frames[t].ay,
                                    frames[t].az};

    for (int d = 0; d < GESTURE_INPUT_DIM; d++) {
      int32_t q = (int32_t)(raw[d] / input_scale + input_zero_point + 0.5f);
      /* clamp to int8 range */
      if (q > 127)
        q = 127;
      if (q < -128)
        q = -128;
      input_data[t * GESTURE_INPUT_DIM + d] = (int8_t)q;
    }
  }

    /* ---- 3. 执行推理 ---- */
    TfLiteStatus status = s_interpreter->Invoke();
    if (status != kTfLiteOk)
    {
        printf("[TFLM] Invoke() failed!\r\n");
        return -1;
    }

  /* ---- 4. 读取输出，反量化，填充结果 ---- */
  TfLiteTensor *output_tensor = s_interpreter->output(0);
  int8_t *output_data = output_tensor->data.int8;
  float output_scale = output_tensor->params.scale;
  int32_t output_zero_point = output_tensor->params.zero_point;

  float max_score = -1.0f;
  int max_index = 0;

    for (int i = 0; i < GESTURE_NUM_CLASSES; i++)
    {
        float score = dequantize_int8(output_data[i], output_scale, output_zero_point);
        result->scores[i] = score;
        if (score > max_score)
        {
        max_score = score;
        max_index = i;
        }
    }

    result->label = (GestureClass)max_index;
    result->confidence = max_score;

    return 0;
}

/* GestureInference_LabelName - 强制放到 .tflm_text section */

TFLM_FRAME_SECTION const char *GestureInference_LabelName(GestureClass label)
{
    switch (label)
    {
        case GESTURE_CIRCLE:
            return "circle";
        case GESTURE_NO_MOTION:
            return "no_motion";
        case GESTURE_SQA:
            return "sqa";
        default:
            return "unknown";
    }
}

} /* extern "C" */
