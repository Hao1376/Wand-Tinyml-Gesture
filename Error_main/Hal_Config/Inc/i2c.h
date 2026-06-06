
#ifndef _I2C_H_
#define _I2C_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f4xx_hal.h"
#include "stm32f4xx_hal_i2c.h"
extern I2C_HandleTypeDef hi2c1;


void MX_I2C1_Init(void);

#ifdef __cplusplus
}
#endif

#endif 
