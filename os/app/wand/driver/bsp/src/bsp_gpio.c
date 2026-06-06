/**
 * @file bsp_gpio.c
 * @author Hao Zhang (hao062234@163.com)
 * @brief BSP 层 GPIO 驱动实现，提供 GPIO 初始化、读写、翻转等基本操作接口
 * @version 0.1
 * @date 2026-04-17
 * 
 * @copyright Copyright (c) 2026
 * 
 */

#include "bsp_gpio.h"

// 将 BSP 模式转换为 HAL 模式
static void BSP_To_HAL_Config(BSP_GPIO_Mode_t mode, GPIO_InitTypeDef *config) {
  switch (mode) {
  case BSP_GPIO_MODE_INPUT:
    config->Mode = GPIO_MODE_INPUT;
    config->Pull = GPIO_NOPULL;
    break;
  case BSP_GPIO_MODE_INPUT_PU:
    config->Mode = GPIO_MODE_INPUT;
    config->Pull = GPIO_PULLUP;
    break;
  case BSP_GPIO_MODE_INPUT_PD:
    config->Mode = GPIO_MODE_INPUT;
    config->Pull = GPIO_PULLDOWN;
    break;
  case BSP_GPIO_MODE_OUTPUT_PP:
    config->Mode = GPIO_MODE_OUTPUT_PP;
    config->Pull = GPIO_NOPULL;
    config->Speed = GPIO_SPEED_FREQ_LOW;
    break;
  case BSP_GPIO_MODE_OUTPUT_OD:
    config->Mode = GPIO_MODE_OUTPUT_OD;
    config->Pull = GPIO_NOPULL;
    config->Speed = GPIO_SPEED_FREQ_LOW;
    break;
  case BSP_GPIO_MODE_IT_RISING:
    config->Mode = GPIO_MODE_IT_RISING;
    config->Pull = GPIO_PULLUP;
    break;
  case BSP_GPIO_MODE_IT_FALLING:
    config->Mode = GPIO_MODE_IT_FALLING;
    config->Pull = GPIO_PULLUP;
    break;
  case BSP_GPIO_MODE_IT_BOTH:
    config->Mode = GPIO_MODE_IT_RISING_FALLING;
    config->Pull = GPIO_PULLUP;
    break;
  case BSP_GPIO_MODE_ANALOG:
    config->Mode = GPIO_MODE_ANALOG;
    config->Pull = GPIO_NOPULL;
    break;
  case BSP_GPIO_MODE_AF_PP:
    config->Mode = GPIO_MODE_AF_PP;
    config->Pull = GPIO_NOPULL;
    config->Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    break;
  case BSP_GPIO_MODE_AF_OD:
    config->Mode = GPIO_MODE_AF_OD;
    config->Pull = GPIO_PULLUP;
    config->Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    break;
  default:
    config->Mode = GPIO_MODE_INPUT;
    config->Pull = GPIO_NOPULL;

    break;
  }
}

void BSP_GPIO_Init(BSP_GPIO *gpio, BSP_GPIO_Mode_t mode)
{
    GPIO_InitTypeDef init = {0};
    init.Pin = gpio->pin;
    LOG_D("BSP_GPIO_Init: port=0x%08lX pin=0x%04X mode=%d alt=%u",
          (unsigned long)(uint32_t)gpio->port, gpio->pin, (int)mode,
          (unsigned)gpio->alternate);
    switch ((uint32_t)gpio->port)
    {
        case (uint32_t)GPIOA:__HAL_RCC_GPIOA_CLK_ENABLE();break;
        case (uint32_t)GPIOB:__HAL_RCC_GPIOB_CLK_ENABLE();break;
        case (uint32_t)GPIOC:__HAL_RCC_GPIOC_CLK_ENABLE();break;
        case (uint32_t)GPIOD:__HAL_RCC_GPIOD_CLK_ENABLE();break;
        case (uint32_t)GPIOE:__HAL_RCC_GPIOE_CLK_ENABLE();break;
        case (uint32_t)GPIOH:__HAL_RCC_GPIOH_CLK_ENABLE();break;
        default:
          LOG_D("BSP_GPIO_Init: UNRECOGNIZED PORT! returning");
          return;
    }
    LOG_D("BSP_GPIO_Init: after CLK_ENABLE, RCC_AHB1ENR=0x%08lX", 
          (unsigned long)RCC->AHB1ENR);
    
    BSP_To_HAL_Config(mode, &init);
    if (gpio->alternate > 0 && (mode == BSP_GPIO_MODE_AF_PP || mode == BSP_GPIO_MODE_AF_OD))
    {
        init.Alternate = gpio->alternate;
    }
    LOG_D("BSP_GPIO_Init: about to call HAL_GPIO_Init, Mode=0x%X Alt=%u "
          "Pin=0x%04X",
          init.Mode, (unsigned)init.Alternate, init.Pin);
    HAL_GPIO_Init(gpio->port, &init);
    LOG_D("BSP_GPIO_Init: after HAL_GPIO_Init, MODER=0x%08lX",
          (unsigned long)(gpio->port->MODER));
    gpio->mode = mode;
    if (mode == BSP_GPIO_MODE_OUTPUT_PP || mode == BSP_GPIO_MODE_OUTPUT_OD ||
        mode == BSP_GPIO_MODE_AF_OD) { // <-- 添加这一行
      gpio->direction = BSP_GPIO_DIR_OUTPUT;
    } else {
      gpio->direction = BSP_GPIO_DIR_INPUT;
    }

    gpio->init = BSP_GPIO_Init;
    gpio->read = BSP_GPIO_Read;
    gpio->write = BSP_GPIO_Write;
    gpio->toggle = BSP_GPIO_Toggle;
}

BSP_GPIO_State_t BSP_GPIO_Read(BSP_GPIO *gpio) {
  return (BSP_GPIO_State_t)HAL_GPIO_ReadPin(gpio->port, gpio->pin);
}

void BSP_GPIO_Write(BSP_GPIO *gpio, BSP_GPIO_State_t state) {
  if (gpio->direction == BSP_GPIO_DIR_OUTPUT) {
    HAL_GPIO_WritePin(gpio->port, gpio->pin, (GPIO_PinState)state);
  }
}

void BSP_GPIO_Toggle(BSP_GPIO *gpio) {
  if (gpio->direction == BSP_GPIO_DIR_OUTPUT) {
    HAL_GPIO_TogglePin(gpio->port, gpio->pin);
  }
}