/**
 * @file    gesture_inference.h
 * @brief   手势识别推理接口
 * @platform STM32F407VET6 + MPU6050 + TFLM
 *
 * 输入: 100帧 x 7维 [qw, qx, qy, qz, ax, ay, az]
 * 输出: 3类手势 { GESTURE_CIRCLE=0, GESTURE_NO_MOTION=1, GESTURE_SQA=2 }
 */

#ifndef _AI_PROCESS_H_
#define _AI_PROCESS_H_

#include <stdint.h>


#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  常量定义                                                            */
/* ------------------------------------------------------------------ */

#define GESTURE_WINDOW_SIZE 150 /* 输入帧数（匹配模型 shape [1,150,7]）*/
#define GESTURE_INPUT_DIM 7     /* 每帧维度: qw,qx,qy,qz,ax,ay,az */
#define GESTURE_NUM_CLASSES 3   /* 类别数    */

/* ------------------------------------------------------------------ */
/*  手势类型枚举                                                         */
/* ------------------------------------------------------------------ */

typedef enum {
  GESTURE_CIRCLE = 0,
  GESTURE_NO_MOTION = 1,
  GESTURE_SQA = 2,
  GESTURE_UNKNOWN = -1
} GestureClass;

/* ------------------------------------------------------------------ */
/*  输入数据结构                                                         */
/* ------------------------------------------------------------------ */

typedef struct {
  float qw, qx, qy, qz; /* 四元数 (EKF 输出) */
  float ax, ay, az;     /* 加速度计 (归一化, 单位: g) */
}__attribute__((packed)) GestureFrame;

/* ------------------------------------------------------------------ */
/*  推理结果结构                                                         */
/* ------------------------------------------------------------------ */

typedef struct {
  GestureClass label;                /* 预测类别  */
  float scores[GESTURE_NUM_CLASSES]; /* 各类概率  */
  float confidence;                  /* 最高概率  */
} GestureResult;

/* ------------------------------------------------------------------ */
/*  公开接口                                                             */
/* ------------------------------------------------------------------ */

extern int __attribute__((long_call)) GestureInference_Init(void);
extern int __attribute__((long_call)) GestureInference_Run(const GestureFrame*, GestureResult*);
extern const char __attribute__((long_call)) *GestureInference_LabelName(GestureClass label);
#ifdef __cplusplus
}
#endif

#endif /* GESTURE_INFERENCE_H */