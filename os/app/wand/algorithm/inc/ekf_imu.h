#ifndef _EKF_IMU_H
#define _EKF_IMU_H

#include "arm_math.h"
#include "mpu6050_raw.h"
#include "stdint.h"
#include "logger.h"

extern void EKF_PROCESS(void);
extern void EKF_VOFA_Send(void);
extern void EKF_Init(void);

extern void EKF_PROCESS_TO_OUTESIDE_DATA(float32_t *qw, float32_t *qx, float32_t *qy,
                                  float32_t *qz, float32_t *ax, float32_t *ay,
                                  float32_t *az);

#endif
