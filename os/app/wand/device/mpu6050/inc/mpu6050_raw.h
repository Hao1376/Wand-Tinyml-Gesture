#ifndef _MPU6050_RAW_H
#define _MPU6050_RAW_H
/*#include "plat_i2c_software.h"*/
#include "bsp_gpio.h"
#include "comm_config.h"
#include "logger.h"
#include "plat_i2c.h"
#include <stdint.h>

#define MPU6050_ADDR (0x68 << 1)

// 寄存器地址
#define MPU6050_PWR_MGMT_1 0x6B
#define MPU6050_SMPLRT_DIV 0x19
#define MPU6050_CONFIG 0x1A
#define MPU6050_GYRO_CONFIG 0x1B
#define MPU6050_ACCEL_CONFIG 0x1C
#define MPU6050_WHO_AM_I 0x75

// 数据输出寄存器首地址
#define MPU6050_ACCEL_OUT 0x3B
#define MPU6050_GYRO_OUT 0x43

extern void MPU6050_Get_Data(int32_t *Accel, int32_t *Gyro, int32_t *Temp);
extern uint8_t MPU6050_Init(void);

#endif
