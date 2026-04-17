/**
 * @file bsp_led.c
 * @author Hao Zhang (hao062234@163.com)
 * @brief bsp_led.c 是 BSP 层 LED 驱动实现，提供 LED 初始化、开/关、翻转、闪烁等接口
 * @version 0.1
 * @date 2026-04-17
 * 
 * @copyright Copyright (c) 2026
 * 
 */

#include "bsp_led.h"
#include <stdint.h>


void BSP_LED_Init(pLED led)
{
    if (led == NULL)
        return;
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    /* GPIO Ports Clock Enable */
    switch ((uint32_t)led->pin.GPIOX)
    {    
        case (uint32_t)GPIOA:
            __HAL_RCC_GPIOA_CLK_ENABLE();
            break;
        case (uint32_t)GPIOB:
            __HAL_RCC_GPIOB_CLK_ENABLE();
            break;
        case (uint32_t)GPIOC:
            __HAL_RCC_GPIOC_CLK_ENABLE();
            break;
        case (uint32_t)GPIOD:
            __HAL_RCC_GPIOD_CLK_ENABLE();
            break;
        case (uint32_t)GPIOE:
            __HAL_RCC_GPIOE_CLK_ENABLE();
            break;
        case (uint32_t)GPIOH:
             __HAL_RCC_GPIOH_CLK_ENABLE();
             break;
        default:
            return;
    }
    GPIO_InitStruct.Pin = led->pin.PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(led->pin.GPIOX, &GPIO_InitStruct);
    HAL_GPIO_WritePin(led->pin.GPIOX, led->pin.PIN, GPIO_PIN_RESET);
}

void BSP_LED_On(pLED led)
{
    if (led == NULL)
        return;
    HAL_GPIO_WritePin(led->pin.GPIOX, led->pin.PIN, GPIO_PIN_SET);
}

void BSP_LED_Off(pLED led)
{
    if (led == NULL)
        return;
    HAL_GPIO_WritePin(led->pin.GPIOX, led->pin.PIN, GPIO_PIN_RESET);
}

void BSP_LED_Toggle(pLED led)
{
    if (led == NULL)
        return;
    HAL_GPIO_TogglePin(led->pin.GPIOX, led->pin.PIN);
}

void BSP_LED_Blink(pLED led, uint32_t ms)
{
    if (led == NULL)
        return;
    BSP_LED_Toggle(led);
    HAL_Delay(ms);
    BSP_LED_Toggle(led);
}