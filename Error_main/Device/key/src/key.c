#include "key.h"
#include "gpio.h"

volatile uint8_t key_pressed = 0;

void key_Init(void) { MX_GPIO_Init(); }

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == KEY_Pin)
    {
        HAL_NVIC_DisableIRQ(EXTI4_IRQn);
        if (HAL_GPIO_ReadPin(KEY_GPIO_Port, KEY_Pin) == GPIO_PIN_RESET)
        {
            key_pressed = 1; // 确认有效按键
        }
        __HAL_GPIO_EXTI_CLEAR_IT(GPIO_PIN_4);
        HAL_NVIC_EnableIRQ(EXTI4_IRQn);
    }
}