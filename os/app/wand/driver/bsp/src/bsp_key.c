/**
 * @file bsp_key.c
 * @author Hao Zhang (hao062234@163.com)
 * @brief BSP 层按键驱动实现，提供按键初始化、状态读取、NVIC 配置等接口
 * @version 0.1
 * @date 2026-04-17
 * 
 * @copyright Copyright (c) 2026
 * 
 */
#include "bsp_key.h"
#include "FreeRTOS.h"
#include "task.h"

/* ============================================================
 *  辅助函数：根据 GPIO_PIN_x → 对应的 IRQn_Type
 *  STM32F407 中断映射：
 *    PIN_0~4   独立中断 (EXTI0_IRQn ~ EXTI4_IRQn)
 *    PIN_5~9   共享中断 (EXTI9_5_IRQn)
 *    PIN_10~15 共享中断 (EXTI15_10_IRQn)
 * ============================================================ */
static IRQn_Type GetIRQn(uint16_t gpio_pin)
{
    switch (gpio_pin) {
        case GPIO_PIN_0:  return EXTI0_IRQn;
        case GPIO_PIN_1:  return EXTI1_IRQn;
        case GPIO_PIN_2:  return EXTI2_IRQn;
        case GPIO_PIN_3:  return EXTI3_IRQn;
        case GPIO_PIN_4:  return EXTI4_IRQn;
        case GPIO_PIN_5:
        case GPIO_PIN_6:
        case GPIO_PIN_7:
        case GPIO_PIN_8:
        case GPIO_PIN_9:  return EXTI9_5_IRQn;
        case GPIO_PIN_10:
        case GPIO_PIN_11:
        case GPIO_PIN_12:
        case GPIO_PIN_13:
        case GPIO_PIN_14:
        case GPIO_PIN_15: return EXTI15_10_IRQn;
        default:          return NonMaskableInt_IRQn;
    }
}

void BSP_KEY_Init(pKEY key)
{
    if (key == NULL)
        return;

    GPIO_InitTypeDef GPIO_InitStruct = {0};

    /* GPIO 时钟使能（按实际端口使能） */
    switch ((uint32_t)key->pin.GPIOX) {
        case (uint32_t)GPIOA: __HAL_RCC_GPIOA_CLK_ENABLE(); break;
        case (uint32_t)GPIOB: __HAL_RCC_GPIOB_CLK_ENABLE(); break;
        case (uint32_t)GPIOC: __HAL_RCC_GPIOC_CLK_ENABLE(); break;
        case (uint32_t)GPIOD: __HAL_RCC_GPIOD_CLK_ENABLE(); break;
        case (uint32_t)GPIOE: __HAL_RCC_GPIOE_CLK_ENABLE(); break;
        case (uint32_t)GPIOH: __HAL_RCC_GPIOH_CLK_ENABLE(); break;
        default:
            return;
    }

    GPIO_InitStruct.Pin  = key->pin.PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(key->pin.GPIOX, &GPIO_InitStruct);

    key->mode = KEY_MODE_POLLING;
}

void BSP_KEY_InitIT(KEY *key)
{
    if (key == NULL)
        return;

    /* ── 1. 时钟使能 ── */
    switch ((uint32_t)key->pin.GPIOX) {
        case (uint32_t)GPIOA: __HAL_RCC_GPIOA_CLK_ENABLE(); break;
        case (uint32_t)GPIOB: __HAL_RCC_GPIOB_CLK_ENABLE(); break;
        case (uint32_t)GPIOC: __HAL_RCC_GPIOC_CLK_ENABLE(); break;
        case (uint32_t)GPIOD: __HAL_RCC_GPIOD_CLK_ENABLE(); break;
        case (uint32_t)GPIOE: __HAL_RCC_GPIOE_CLK_ENABLE(); break;
        case (uint32_t)GPIOH: __HAL_RCC_GPIOH_CLK_ENABLE(); break;
        default:
            return;
    }
    __HAL_RCC_SYSCFG_CLK_ENABLE();       /* EXTI 映射需要 SYSCFG 时钟 */

    /* ── 2. GPIO 配置为中断模式 ── */
    GPIO_InitTypeDef gpio_init = {0};
    gpio_init.Pin   = key->pin.PIN;
    gpio_init.Mode  = (key->mode == KEY_MODE_IT_FALLING) ? GPIO_MODE_IT_FALLING :(key->mode == KEY_MODE_IT_RISING)  ? GPIO_MODE_IT_RISING : GPIO_MODE_IT_RISING_FALLING;
    gpio_init.Pull  = GPIO_PULLUP;
    gpio_init.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(key->pin.GPIOX, &gpio_init);

    /* ── 3. GPIO  EXTI 映射─ */
    EXTI_HandleTypeDef hexti;
    EXTI_ConfigTypeDef exti_config = {0};

    exti_config.Line     = key->pin.PIN;
    exti_config.Mode     = EXTI_MODE_INTERRUPT;
    exti_config.Trigger  = (key->mode == KEY_MODE_IT_FALLING) ? EXTI_TRIGGER_FALLING :(key->mode == KEY_MODE_IT_RISING)  ? EXTI_TRIGGER_RISING : EXTI_TRIGGER_RISING_FALLING;
    exti_config.GPIOSel  = (key->pin.GPIOX == GPIOA) ? EXTI_GPIOA :
                           (key->pin.GPIOX == GPIOB) ? EXTI_GPIOB :
                           (key->pin.GPIOX == GPIOC) ? EXTI_GPIOC :
                           (key->pin.GPIOX == GPIOD) ? EXTI_GPIOD :  
                           (key->pin.GPIOX == GPIOE) ? EXTI_GPIOE : EXTI_GPIOA;
    hexti.Line = key->pin.PIN;
    HAL_EXTI_SetConfigLine(&hexti, &exti_config);

    /* ── 4. NVIC 配置 ── */
    IRQn_Type irqn = GetIRQn(key->pin.PIN);
    HAL_NVIC_SetPriority(irqn, key->priority, 0);
    HAL_NVIC_EnableIRQ(irqn);
}

KEY_STATE BSP_KEY_Read(pKEY key)
{
    if (key == NULL)
        return KEY_STATE_RELEASED;
    GPIO_PinState pin_state = HAL_GPIO_ReadPin(key->pin.GPIOX, key->pin.PIN);
    return (pin_state == GPIO_PIN_RESET) ? KEY_STATE_PRESSED : KEY_STATE_RELEASED;
}

bool BSP_KEY_IsPressed(pKEY key)
{
    if (key == NULL)
        return false;
    return (BSP_KEY_Read(key) == KEY_STATE_PRESSED);
}

bool BSP_KEY_IsReleased(pKEY key)
{
    if (key == NULL)
        return false;
    return (BSP_KEY_Read(key) == KEY_STATE_RELEASED);
}

void BSP_KEY_SetNVIC(pKEY key, uint32_t preempt_priority, uint32_t sub_priority)
{
    if (key == NULL)
        return;
    HAL_NVIC_SetPriority(key->pin.IRQn, preempt_priority, sub_priority);
    HAL_NVIC_EnableIRQ(key->pin.IRQn);
}

void BSP_KEY_ClearNVIC(pKEY key)
{
    if (key == NULL)
        return;
    HAL_NVIC_DisableIRQ(key->pin.IRQn);
}

void BSP_KEY_UpdateState(pKEY key)
{
    if (key == NULL)
        return;
    key->last_state = key->now_state;
    key->now_state = BSP_KEY_Read(key);
}
