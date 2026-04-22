/**
 * @file task_mpu6050.c
 * @author Hao Zhang (hao062234@163.com)
 * @brief MPU6050任务处理
 * @version 0.1
 * @date 2026-04-17
 * 
 * @copyright Copyright (c) 2026
 * 
 */


#include "logger.h"
#include "task_defines.h"
#include "plat_led.h"
#include "bsp_key.h"
#include "plat_key.h"
#include "ekf_imu.h"

#define MAX_FRAME 150
static uint16_t imu_index = 0;
    // 当前已采集帧数
static uint8_t is_collecting = 0;   // 是否正在采集标志
#define SAMPLE_INTERVAL_MS 10 // 采样间隔 100Hz




#ifdef COLLECT_MPU_DATA

/**
 * @brief 收集MPU6050数据的任务实现，这边主要是发给上位机做数据采集训练用
 * 
 * @param argument 
 */
void Collect_MPU6050_DataTask(void *argument)
{
    LED_Status led_mode;
    KEY_Event_t key_event;

    LOG_I("MPU6050 Collect Task Started!");

    for (;;)
    {
        // 非阻塞方式检查按键事件
        if (xQueueReceive(xQueue_Key, &key_event, pdMS_TO_TICKS(10)) == pdTRUE)
        {

            if (key_event == KEY_EVENT_SHORT_PRESS)
            {
                // ========== 开始采集 ==========

                // 1. LED 快闪提示开始采集
                led_mode = LED_FAST;
                xQueueSend(xQueue_Led, &led_mode, 0);


                // LED 常亮表示完成
                led_mode = LED_ON;
                xQueueSend(xQueue_Led, &led_mode, 0);

            
            }
        }
        
        // 空闲时让出 CPU
        taskYIELD();
    }
}
#endif