/**
 * @file task_key.c
 * @author Hao Zhang (hao062234@163.com)
 * @brief KEY Task 实现
 * @version 0.1
 * @date 2026-04-17
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "task_defines.h"
#include "plat_key.h"
#include "ota_trigger.h"
#include "logger.h"                    /* 新增 */

static inline KEY_Event_t DetermineKeyEvent(TickType_t duration)
{
    const TickType_t long_press_threshold = pdMS_TO_TICKS(KEY_CHAOSHI);
    return (duration >= long_press_threshold) ? KEY_EVENT_LONG_PRESS : KEY_EVENT_SHORT_PRESS;
}

static void Key_Task_process(void)
{
    static TickType_t press_start_tick = 0;
    static bool is_key_pressed = false;
    KEY_STATE current_state;

    /* 消抖延时 */
    vTaskDelay(pdMS_TO_TICKS(20));

    /* 读取 D1（轮询模式按键）*/
    current_state = KEY_READ(KEY_D1);

    if (current_state == KEY_STATE_PRESSED && !is_key_pressed)
    {
        press_start_tick = xTaskGetTickCount();
        is_key_pressed = true;
        return;
    }

    if (current_state == KEY_STATE_RELEASED && is_key_pressed)
    {
        TickType_t press_duration = xTaskGetTickCount() - press_start_tick;
        is_key_pressed = false;

        KEY_Event_t event = DetermineKeyEvent(press_duration);
        xQueueSend(xQueue_Key, &event, 0);

        LOG_I("Key event: %s", (event == KEY_EVENT_LONG_PRESS) ? "LONG" : "SHORT");

        if (event == KEY_EVENT_LONG_PRESS)
        {
            Boot_Trigger_EnterBootloader();
        }
        return;
    }

    xSemaphoreGive(xBinarySem_Key);
}

void App_KeyTask(void *argument)
{
    for (;;)
    {
        if (xSemaphoreTake(xBinarySem_Key, portMAX_DELAY) == pdTRUE)
        {
            Key_Task_process();
        }
    }
}
