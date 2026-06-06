#ifndef _PLAT_I2C_H
#define _PLAT_I2C_H
#include "bsp_i2c.h"
#include "plat_os.h"

extern BSP_I2C MPU6050_I2C;
extern BSP_I2C OLED_I2C;
extern void OLED_DMA_Init(void);
#endif
