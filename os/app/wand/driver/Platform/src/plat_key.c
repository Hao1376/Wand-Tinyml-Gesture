
/**
 * @file plat_key.c
 * @author Hao Zhang (hao062234@163.com)
 * @brief 该文件为Plat层，主要是对板载按键的具体实现
 * @version 0.1
 * @date 2026-04-17
 * 
 * @copyright Copyright (c) 2026
 * 
 */
#include "plat_key.h"

/* ============================================================
 *  按键实例定义（板级接线表）
 *
 *  D0: PE0   暂不使用（仅作初始化）
 *  D1: PE1   中断模式 / 双边沿触发（功能键：长按进 Bootloader）
 * ============================================================ */

KEY KEY_D0 = {.pin = {.GPIOX = GPIOE, .PIN = GPIO_PIN_0, .IRQn = EXTI0_IRQn},
              .now_state = KEY_STATE_RELEASED,
              .last_state = KEY_STATE_RELEASED,
              .mode = KEY_MODE_IT_RISING_FALLING,
              .priority = 5, /* NVIC 抢占优先级: 5（中等）*/

              /* ── 函数指针绑定 BSP 层实现 ── */
              .init = BSP_KEY_Init,
              .init_it = BSP_KEY_InitIT,
              .read = BSP_KEY_Read,
              .is_pressed = BSP_KEY_IsPressed,
              .is_released = BSP_KEY_IsReleased,
              .set_NVIC = BSP_KEY_SetNVIC,
              .clear_NVIC = BSP_KEY_ClearNVIC,
              .update_state = BSP_KEY_UpdateState};

KEY KEY_D1 = {.pin = {.GPIOX = GPIOE, .PIN = GPIO_PIN_1, .IRQn = EXTI1_IRQn},
              .now_state = KEY_STATE_RELEASED,
              .last_state = KEY_STATE_RELEASED,
              .mode = KEY_MODE_IT_RISING_FALLING, /* 下降沿触发（按下瞬间）*/
              .priority = 5, /* NVIC 抢占优先级: 5（中等）*/

              /* ── 函数指针绑定 BSP 层实现 ── */
              .init = BSP_KEY_Init,
              .init_it = BSP_KEY_InitIT,
              .read = BSP_KEY_Read,
              .is_pressed = BSP_KEY_IsPressed,
              .is_released = BSP_KEY_IsReleased,
              .set_NVIC = BSP_KEY_SetNVIC,
              .clear_NVIC = BSP_KEY_ClearNVIC,
              .update_state = BSP_KEY_UpdateState};

/*
 * 注意：NVIC 配置已在 BSP_KEY_InitIT() 内部完成
 * （使用 key->priority 字段，即上面设的 5）
 * 无需在此重复调用 KEY_SET_NVIC
 */
void platform_keys_init(void) {
  
  KEY_INIT_IT(KEY_D0);
  KEY_INIT_IT(KEY_D1);

}
