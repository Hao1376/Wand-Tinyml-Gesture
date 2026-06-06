#ifndef __BSP_GPIO_H
#define __BSP_GPIO_H

#include "stm32f4xx_hal.h"
#include <stdbool.h>
#include <stdint.h>
#include "logger.h"


// BSP 层 GPIO 模式枚举（用户友好型）
typedef enum {
  BSP_GPIO_MODE_INPUT,      // 输入浮空
  BSP_GPIO_MODE_INPUT_PU,   // 输入上拉
  BSP_GPIO_MODE_INPUT_PD,   // 输入下拉
  BSP_GPIO_MODE_OUTPUT_PP,  // 输出推挽
  BSP_GPIO_MODE_OUTPUT_OD,  // 输出开漏
  BSP_GPIO_MODE_IT_RISING,  // 中断上升沿
  BSP_GPIO_MODE_IT_FALLING, // 中断下降沿
  BSP_GPIO_MODE_IT_BOTH,    // 中断双边沿
  BSP_GPIO_MODE_ANALOG,      // 模拟输入
  BSP_GPIO_MODE_AF_PP,       // 复用推挽
  BSP_GPIO_MODE_AF_OD         // 复用开漏
} BSP_GPIO_Mode_t;

// GPIO 方向枚举
typedef enum { BSP_GPIO_DIR_INPUT, BSP_GPIO_DIR_OUTPUT } BSP_GPIO_Dir_t;

// GPIO 状态枚举
typedef enum { BSP_GPIO_LOW = 0, BSP_GPIO_HIGH = 1 } BSP_GPIO_State_t;


typedef struct BSP_GPIO {
  GPIO_TypeDef *port;       // GPIO 端口 (GPIOA~G)
  uint16_t pin;             // GPIO 引脚 (GPIO_PIN_0 ~ GPIO_PIN_15)
  BSP_GPIO_Dir_t direction; // 当前方向
  BSP_GPIO_Mode_t mode;     // 当前模式
  uint8_t alternate;        // AF 编号 

  void (*init)(struct BSP_GPIO *gpio, BSP_GPIO_Mode_t mode);
  BSP_GPIO_State_t (*read)(struct BSP_GPIO *gpio);
  void (*write)(struct BSP_GPIO *gpio, BSP_GPIO_State_t state);
  void (*toggle)(struct BSP_GPIO *gpio);
} BSP_GPIO;

// BSP 层函数声明
void BSP_GPIO_Init(BSP_GPIO *gpio, BSP_GPIO_Mode_t mode);
BSP_GPIO_State_t BSP_GPIO_Read(BSP_GPIO *gpio);
void BSP_GPIO_Write(BSP_GPIO *gpio, BSP_GPIO_State_t state);
void BSP_GPIO_Toggle(BSP_GPIO *gpio);

#endif /* __BSP_GPIO_H */