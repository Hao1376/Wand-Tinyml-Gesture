/**
 * @file plat_led.c
 * @author Hao Zhang (hao062234@163.com)
 * @brief 此处是根据板载LED的具体实现，提供了平台层接口
 * @version 0.1
 * @date 2026-04-17
 * 
 * @copyright Copyright (c) 2026
 * 
 */
#include "plat_led.h"


LED LED_D2 = {.pin = {.GPIOX = GPIOA, .PIN = GPIO_PIN_6},
              .init = BSP_LED_Init,
              .on   = BSP_LED_On,
              .off  = BSP_LED_Off,
              .toggle = BSP_LED_Toggle,
              .blink  = BSP_LED_Blink};

LED LED_D3 = {.pin = {.GPIOX = GPIOA, .PIN = GPIO_PIN_7},
              .init = BSP_LED_Init,
              .on   = BSP_LED_On,
              .off  = BSP_LED_Off,
              .toggle = BSP_LED_Toggle,
              .blink  = BSP_LED_Blink};

/* LED 当前运行状态（供 task_led 使用） */
static LED_Status s_currentMode = LED_SLOW;
static uint32_t    s_lastToggleTick = 0;

void platform_leds_init(void)
{
    LED_D2.init(&LED_D2);
    LED_D3.init(&LED_D3);
    /* 默认状态：D2 亮起表示系统启动完成 */
    LED_ON(LED_D2);
    LED_OFF(LED_D3);
}

/*
 * 设置 LED 模式（非阻塞！只设置状态，不做延时）
 * 实际的闪烁由 App_LedTask 在循环中驱动
 */
void LED_Process(LED_Status mode)
{
    /* 模式切换时立即执行一次动作 */
    if (mode != s_currentMode)
    {
        s_currentMode = mode;
        s_lastToggleTick = xTaskGetTickCount();

        switch (mode)
        {
            case LED_FAST:
            case LED_SLOW:
                LED_OFF(LED_D2);   /* 先熄灭，等下次 toggle 时亮起 */
                break;
            case LED_ON:
                LED_ON(LED_D2);
                break;
            case LED_OFF:
                LED_OFF(LED_D2);
                break;
            default:
                break;
        }
    }
}

/*
 * 由 task_led 周期性调用，处理实际的闪烁逻辑
 * 返回值: 下次调用的间隔(ms)，让 task_led 可以动态调整 delay
 */
uint32_t LED_Tick(void)
{
    uint32_t interval = 0;

    switch (s_currentMode)
    {
        case LED_FAST:
            interval = 100;
            break;
        case LED_SLOW:
            interval = 500;
            break;
        case LED_ON:
        case LED_OFF:
        default:
            return 10;   /* ON/OFF 模式不需要 tick，返回最小值即可 */
    }

    if (xTaskGetTickCount() - s_lastToggleTick >= interval)
    {
        s_lastToggleTick = xTaskGetTickCount();
        LED_TOGGLE(LED_D2);
    }

    return 10;  /* 默认 10ms 检查一次 */
}
