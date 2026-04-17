/**
 * @file task_led.c
 * @author Hao Zhang (hao062234@163.com)
 * @brief LED任务处理与实现
 * @version 0.1
 * @date 2026-04-17
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "task_defines.h"
#include "plat_led.h"

void App_LedTask(void *argument)
{
    LED_Status mode = LED_SLOW;  /* 默认慢闪 */
    uint32_t tick_interval = 10;

    for (;;)
    {
        /* 检查是否有新模式到来 */
        if (xQueueReceive(xQueue_Led, &mode, 0) == pdTRUE)
        {
            LED_Process(mode);
        }

        /* 非阻塞 LED tick */
        tick_interval = LED_Tick();
        vTaskDelay(pdMS_TO_TICKS(tick_interval));
    }
}
