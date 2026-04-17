#ifndef _BSP_LED_H
#define _BSP_LED_H
#include "stm32f4xx_hal.h"

typedef struct IO {
  GPIO_TypeDef *GPIOX;
  uint16_t PIN;
} LED_IO;

typedef struct LED {
  LED_IO pin;
  
  void (*init)(struct LED *led);
  void (*on)(struct LED *led);
  void (*off)(struct LED *led);
  void (*toggle)(struct LED *led);
  void (*blink)(struct LED *led, uint32_t ms);

} LED, *pLED;

void BSP_LED_Init(pLED led);
void BSP_LED_On(pLED led);
void BSP_LED_Off(pLED led);
void BSP_LED_Toggle(pLED led);
void BSP_LED_Blink(pLED led, uint32_t ms);


#endif // _BSP_LED_H