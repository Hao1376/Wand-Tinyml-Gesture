/**
 * @file mpu6050_raw.c
 * @author Hao Zhang (hao062234@163.com)
 * @brief MPU6050 驱动实现，提供初始化和数据读取接口
 * @version 0.1
 * @date 2026-04-17
 * 
 * @copyright Copyright (c) 2026
 * 
 */

#include "mpu6050_raw.h"
/* ========================= MPU6050驱动 ========================= */

BSP_GPIO mpu6050_scl={
    .port = GPIOB,
    .pin = GPIO_PIN_6,
    .direction = BSP_GPIO_DIR_OUTPUT,
    .mode = BSP_GPIO_MODE_OUTPUT_OD,
    .init = BSP_GPIO_Init,
    .read = BSP_GPIO_Read,
    .write = BSP_GPIO_Write,
    .toggle = BSP_GPIO_Toggle
};
BSP_GPIO mpu6050_sda = {
    .port = GPIOB,
    .pin = GPIO_PIN_7,
    .direction = BSP_GPIO_DIR_OUTPUT,
    .mode = BSP_GPIO_MODE_OUTPUT_OD,
    .init = BSP_GPIO_Init,
    .read = BSP_GPIO_Read,
    .write = BSP_GPIO_Write,
    .toggle = BSP_GPIO_Toggle
};

static inline void MPU6050_GPIO_Init(void)
{
    mpu6050_scl.init(&mpu6050_scl, BSP_GPIO_MODE_OUTPUT_OD);
    mpu6050_sda.init(&mpu6050_sda, BSP_GPIO_MODE_OUTPUT_OD);
}


uint8_t MPU6050_Init(void) {
    uint8_t check;
    uint8_t Data;
    MPU6050_GPIO_Init();
    Data = 0x00;
    if (I2C_Write_Buffer(MPU6050_ADDR, MPU6050_PWR_MGMT_1, 1, &Data) != 0)
        return 1;

    for (volatile int i = 0; i < 10000; i++);

    Data = 1;
    if (I2C_Write_Buffer(MPU6050_ADDR, MPU6050_SMPLRT_DIV, 1, &Data) != 0)
        return 1;

    Data = 0x01;
    if (I2C_Write_Buffer(MPU6050_ADDR, MPU6050_CONFIG, 1, &Data) != 0)
        return 1;

    Data = 0x18; // ±2000 dps
    if (I2C_Write_Buffer(MPU6050_ADDR, MPU6050_GYRO_CONFIG, 1, &Data) != 0)
        return 1;

    Data = 0x00; // ±2g
    if (I2C_Write_Buffer(MPU6050_ADDR, MPU6050_ACCEL_CONFIG, 1, &Data) != 0)
        return 1;

    if (I2C_Read_Buffer(MPU6050_ADDR, MPU6050_WHO_AM_I, 1, &check) != 0)
        return 1;

    return (check == 0x68) ? 0 : 1;
}

void MPU6050_Get_Data(int32_t *Accel, int32_t *Gyro, int32_t *Temp) {
  uint8_t buf[14];

  if (I2C_Read_Buffer(MPU6050_ADDR, MPU6050_ACCEL_OUT, 14, buf) != 0) {
    Accel[0] = Accel[1] = Accel[2] = 0;
    Gyro[0] = Gyro[1] = Gyro[2] = 0;
    *Temp = 0;
    return;
  }

  /* 传感器寄存器高字节在前 */
  Accel[0] = (int32_t)(int16_t)((buf[0] << 8) | buf[1]);
  Accel[1] = (int32_t)(int16_t)((buf[2] << 8) | buf[3]);
  Accel[2] = (int32_t)(int16_t)((buf[4] << 8) | buf[5]);

  *Temp = (int32_t)(int16_t)((buf[6] << 8) | buf[7]);

  Gyro[0] = (int32_t)(int16_t)((buf[8] << 8) | buf[9]);
  Gyro[1] = (int32_t)(int16_t)((buf[10] << 8) | buf[11]);
  Gyro[2] = (int32_t)(int16_t)((buf[12] << 8) | buf[13]);
}

