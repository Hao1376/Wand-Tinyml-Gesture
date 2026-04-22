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
#include "stm32f407xx.h"
#include "mpu6050_raw.h"
/* ========================= MPU6050驱动 ========================= */

/*BSP_GPIO mpu6050_scl={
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
};*/

static inline int MPU6050_I2C_Init(void)
{
    return MPU6050_I2C.init(&MPU6050_I2C);
}


uint8_t MPU6050_Init(void) {
    uint8_t check;
    uint8_t Data;


    LOG_D("I2C scan done");

    if (MPU6050_I2C_Init() != EVENT_OK) {
        LOG_D("I2C Init failed!");
        return 1;
    }
    // 1. 初始化 I2C
    LOG_D("GPIOB MODER=0x%08lX AFR[0]=0x%08lX AFR[1]=0x%08lX OTYPER=0x%08lX "
          "PUPDR=0x%08lX",
          (unsigned long)GPIOB->MODER,
          (unsigned long)GPIOB->AFR[0], // AFRL → AFR[0]
          (unsigned long)GPIOB->AFR[1], // AFRH → AFR[1]
          (unsigned long)GPIOB->OTYPER, (unsigned long)GPIOB->PUPDR);

    LOG_D("I2C1 CR1=0x%04X CR2=0x%04X CCR=0x%04X TRISE=0x%04X SR1=0x%04X "
          "SR2=0x%04X",
          I2C1->CR1, I2C1->CR2, I2C1->CCR, I2C1->TRISE, I2C1->SR1, I2C1->SR2);

    // I2C 总线扫描
    for (uint8_t addr = 0x08; addr < 0x78; addr++) { // 跳过保留地址
      if (HAL_I2C_IsDeviceReady(&MPU6050_I2C.handle, addr << 1, 1, 10) ==
          HAL_OK) {
        LOG_D("I2C device found at 0x%02X", addr);
      }
    }
    /*if (BSP_I2C_Read(&MPU6050_I2C, MPU6050_ADDR, MPU6050_WHO_AM_I, &check, 1) !=EVENT_OK)
    {
        LOG_D("Failed to read WHO_AM_I");
        return 1;
    }*/
    if (BSP_I2C_Read(&MPU6050_I2C, MPU6050_ADDR, MPU6050_WHO_AM_I, &check, 1) != 0)
      {if (check != 0x68) {LOG_D("Invalid WHO_AM_I: 0x%02X", check);}}

    // 3. 唤醒 MPU6050（关键！）
    Data = 0x00; // 清除 SLEEP 位，选择内部时钟
    if (BSP_I2C_Write(&MPU6050_I2C, MPU6050_ADDR, MPU6050_PWR_MGMT_1, &Data, 1) != 0) {
        LOG_D("Failed to wake up MPU6050");
        return 1;
    }
    for (volatile int i = 0; i < 10000; i++);
    // 4. 设置采样率 (1kHz / (1 + SMPLRT_DIV))
    Data = 0x00; // 1kHz
    if (BSP_I2C_Write(&MPU6050_I2C, MPU6050_ADDR, MPU6050_SMPLRT_DIV, &Data, 1) != 0) {
        LOG_D("Failed to set SMPLRT_DIV");
        return 1;
    }

    // 5. 配置数字低通滤波器
    Data = 0x01; // 184Hz BW
    if (BSP_I2C_Write(&MPU6050_I2C, MPU6050_ADDR, MPU6050_CONFIG, &Data, 1) != 0) {
        LOG_D("Failed to set CONFIG");
        return 1;
    }

    // 6. 配置陀螺仪量程 (±2000 dps)
    Data = 0x18; 
    if (BSP_I2C_Write(&MPU6050_I2C, MPU6050_ADDR, MPU6050_GYRO_CONFIG, &Data, 1) != 0) {
        LOG_D("Failed to set GYRO_CONFIG");
        return 1;
    }

    // 7. 配置加速度计量程 (±2g)
    Data = 0x00;
    if (BSP_I2C_Write(&MPU6050_I2C, MPU6050_ADDR, MPU6050_ACCEL_CONFIG, &Data, 1) != 0) {
        LOG_D("Failed to set ACCEL_CONFIG");
        return 1;
    }

    LOG_D("MPU6050 initialized successfully!");
    return 0; // 成功
}

void MPU6050_Get_Data(int32_t *Accel, int32_t *Gyro, int32_t *Temp) {
  uint8_t buf[14];

  if (BSP_I2C_Read(&MPU6050_I2C, MPU6050_ADDR, MPU6050_ACCEL_OUT, buf, 14) !=0) {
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

