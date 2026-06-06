#ifndef _TASK_DEFINES_H
#define _TASK_DEFINES_H

#include "FreeRTOS.h"
#include "queue.h"
#include "semphr.h"
#include "task.h"
#include "comm_config.h"
#include "logger.h"
#include "oled_driver.h"
extern xTaskHandle xKeyTaskHandle;
extern xTaskHandle xMPU6050TaskHandle;
extern xTaskHandle xLedTaskHandle;
extern xTaskHandle Collect_MPU6050_DataTask_Handler;

extern QueueHandle_t xQueue_Key;
extern QueueHandle_t xQueue_Led;
extern SemaphoreHandle_t xBinarySem_Key ;
extern SemaphoreHandle_t xMutex_Uart;



extern void App_KeyTask(void *argument);
extern void App_MPU6050Task(void *argument);
extern void App_LedTask(void *argument);
extern void Collect_MPU6050_DataTask(void *argument);
extern void GestureTask(void *argument);
extern void App_FlashTask(void *argument);
extern void RTOS_Init(void);

#endif
