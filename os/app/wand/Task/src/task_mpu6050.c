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


#include "task_defines.h"
#include "plat_led.h"
#include "bsp_key.h"
#include "plat_key.h"
#include "ekf_imu.h"
#include "nnom_process.h"
#define MAX_FRAME 150
uint16_t imu_index = 0;


/**
 * @brief 初始化imu_idx
 * 
 */
inline static void wand_reset_capture(void)
{
	imu_index = 0;
}



/**
 * @brief 获取一帧四元数，存入在NNOM_PROCESS的imu_seq缓冲区
 * 
 * @return uint8_t 
 */

uint8_t wand_capture_one_frame(void) 
{
	if(imu_index>=MAX_FRAME)
	{
	    return 2;//已满
	}
	EKF_PROCESS();
    imu_seq[imu_index][0] = State_Vector_Data[0];
    imu_seq[imu_index][1] = State_Vector_Data[1];
    imu_seq[imu_index][2] = State_Vector_Data[2];
    imu_seq[imu_index][3] = State_Vector_Data[3];
	  imu_index++;
      
	  return 1; 
}

#ifndef COLLECT_MPU_DATA
void App_MPU6050Task(void *argument)
{
    uint8_t capture_status = 0;
	int8_t result=0;
	LED_Status led_mode;
    KEY_Event_t key_event;
    for (;;)
    {

    if (xQueueReceive(xQueue_Key, &key_event, 0) == pdTRUE)
    {
        if (key_event== KEY_EVENT_SHORT_PRESS)
        {
			led_mode = LED_FAST;
			xQueueSend(xQueue_Led, &led_mode, 0);
			wand_reset_capture();
            while (1) 
			{
              capture_status=wand_capture_one_frame();
              if (capture_status == 2){break; }// 完成
              vTaskDelay(pdMS_TO_TICKS(10));
            }
			led_mode = LED_ON;
			xQueueSend(xQueue_Led, &led_mode, 0);
			vTaskDelay(pdMS_TO_TICKS(10));
			result = model_get_output();
        }
      }
    }
}
#else
void Collect_MPU6050_DataTask(void *argument)
{
  LED_Status led_mode;
  uint8_t key_event;
  uint8_t capture_status=0;
  for (;;)
    {

        if (xQueueReceive(xQueue_Key, &key_event, 0) == pdTRUE)
        {
            if (key_event == KEY_EVENT_SHORT_PRESS)
            {
                wand_reset_capture();
                while (1) 
				{
                  capture_status=wand_capture_one_frame();
				  EKF_VOFA_Send();
                  if (capture_status == 2)
                    break; // 完成
                  vTaskDelay(pdMS_TO_TICKS(10));
                }
                led_mode = LED_ON;
                xQueueSend(xQueue_Led, &led_mode, 0); // 将当前LED模式发送到LED任务
                vTaskDelay(pdMS_TO_TICKS(10));
            }
        }
    }
}
#endif