#ifndef _KEY_H_
#define _KEY_H_

#include "gpio.h"
#include "stm32f4xx_hal.h"

extern volatile uint8_t key_pressed;
extern void key_Init(void);

#define KEY_GPIO_Port GPIOE
#define KEY_Pin GPIO_PIN_4

#endif