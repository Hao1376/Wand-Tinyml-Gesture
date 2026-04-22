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
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/micro/micro_mutable_op_resolver.h"
#include "tensorflow/lite/micro/system_setup.h"
#include "tensorflow/lite/schema/schema_generated.h"
#include "tensorflow/lite/micro/cortex_m_generic/debug_log_callback.h"

#include <stdio.h>  /* printf (调试用，部署时可去掉) */
#include <string.h> /* memset */

/* 注册 TFLM DebugLog 回调，让 MicroPrintf 输出到串口 */
static void tflm_debug_log_callback(const char *s) {
    printf("[TFLM] %s", s);
}

/* ================================================================== */
/*  配置区                                                               */
/* ================================================================== */

/*
 * TFLM 框架段：强制放到 TFLM_FRAME (0x08060000)
 * 所有标记了这个属性的代码都会被链接器放到 TFLM_FRAME 区域
 */
#define TFLM_FRAME_SECTION __attribute__((section(".tflm_text")))

/*
 * Arena 大小：模型很小，实际约需 20-30KB
 * 64KB 够用（arena_used_bytes 失败时只用了 1340 字节说明问题不在大小）
 */
#define TENSOR_ARENA_SIZE (64 * 1024)

/* ================================================================== */
/*  静态资源 (全局，只分配一次)                                           */
/* ================================================================== */

/* 对齐到16字节：Cortex-M4 SIMD 指令对齐要求 */
static uint8_t s_tensor_arena[TENSOR_ARENA_SIZE] __attribute__((aligned(16)))__attribute__((section(".ccmram")));

/* 模型对象 */
static const tflite::Model *s_model = nullptr;

/* 算子解析器
 * 模板参数 = 注册算子数量上限（必须 >= 实际注册数！）
 * 本模型用到 7 个: EXPAND_DIMS, CONV_2D, RESHAPE, MAX_POOL_2D, MEAN,
 *   FULLY_CONNECTED, SOFTMAX
 */
static tflite::MicroMutableOpResolver<7> s_resolver ;

/* 解释器 */
static tflite::MicroInterpreter *s_interpreter = nullptr;

/* 解释器内存（避免动态分配）*/
static uint8_t s_interpreter_buf[sizeof(tflite::MicroInterpreter)]
    __attribute__((aligned(16)));

/* 初始化标志 */
static int s_initialized = 0;

/* ================================================================== */
/*  内部辅助：INT8 反量化到 float                                         */
/* ================================================================== */

static inline float dequantize_int8(int8_t val, float scale,
                                    int32_t zero_point) {
  return scale * (float)((int32_t)val - zero_point);
}



//*这里要 extern C 主要是暴露接口给主程序，这边具体的CPP实现方法被封装在另一份内存空间，实现硬链接,详见LD文件！！！*/
extern "C" {

/* GestureInference_Init - 强制放到 .tflm_text section */

TFLM_FRAME_SECTION int GestureInference_Init(void)
{
    if (s_initialized)
    {
         return 0; 
    }

    /* 0. 注册 TFLM debug log 回调，让 MicroPrintf 输出到串口 */
    RegisterDebugLogCallback(tflm_debug_log_callback);

    /* 1. 加载模型 FlatBuffer */
    s_model = tflite::GetModel(gesture_model_tflite);
    printf("[TFLM] Model version=%lu, schema_version=%d\r\n",(unsigned long)s_model->version(), TFLITE_SCHEMA_VERSION);

    /* 1.5 打印模型使用的算子列表 */
    if (s_model->operator_codes() != nullptr)
    {
        printf("[TFLM] Model operators: %d total\r\n",s_model->operator_codes()->size());
        for (uint32_t i = 0; i < s_model->operator_codes()->size(); i++)
        {
            auto *op_code = s_model->operator_codes()->Get(i);
            if (op_code != nullptr)
            {
                printf("[TFLM]   op[%u] = %s (builtin_code=%d, version=%d)\r\n",
                    i,
                    tflite::EnumNameBuiltinOperator((tflite::BuiltinOperator)op_code->builtin_code()),
                    op_code->builtin_code(),
                    op_code->version());
                    
                if (op_code->custom_code() != nullptr)
                {
                    printf("[TFLM]     custom: %s\r\n", op_code->custom_code()->c_str());
                }
            }
        }
    }
    if (s_model->subgraphs() != nullptr && s_model->subgraphs()->size() > 0) 
    {
        auto *subgraph = s_model->subgraphs()->Get(0);
        printf("[TFLM] Subgraph 0: %d tensors, %d operators\r\n",
            subgraph->tensors() ? subgraph->tensors()->size() : 0,
            subgraph->operators() ? subgraph->operators()->size() : 0);
    }

    /* 3. 注册算子（必须覆盖模型用到的所有算子）*/
    s_resolver.AddExpandDims();
    s_resolver.AddConv2D();
    s_resolver.AddMaxPool2D();
    s_resolver.AddMean();
    s_resolver.AddFullyConnected();
    s_resolver.AddSoftmax();
    s_resolver.AddReshape();

    /* 4. 创建解释器（placement new，不用 heap）*/
    s_interpreter = new (s_interpreter_buf) tflite::MicroInterpreter(
        s_model, s_resolver, s_tensor_arena, TENSOR_ARENA_SIZE);

  /* 5. 分配张量内存 */
  TfLiteStatus status = s_interpreter->AllocateTensors();
  if (status != kTfLiteOk) {
    printf("[TFLM] AllocateTensors() failed! status=%d\r\n", (int)status);
    printf("[TFLM] Arena ptr=%p size=%u\r\n", s_tensor_arena, (unsigned)TENSOR_ARENA_SIZE);
    /* 尝试获取 arena_used_bytes，即使失败也可能有部分信息 */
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

  /* 期望: input shape=(1,100,7), type=kTfLiteInt8(9) */
  if (input->dims->data[1] != GESTURE_WINDOW_SIZE ||
      input->dims->data[2] != GESTURE_INPUT_DIM || input->type != kTfLiteInt8) {
    printf("[TFLM] Input tensor shape/type mismatch!\r\n");
    return -1;
  }

  s_initialized = 1;
  return 0;
}

/* GestureInference_Run - 强制放到 .tflm_text section */
TFLM_FRAME_SECTION
int GestureInference_Run(const GestureFrame *frames, GestureResult *result) {
  if (!s_initialized || frames == nullptr || result == nullptr) {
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
