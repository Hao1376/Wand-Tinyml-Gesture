/**
 * @file task_create.c
 * @author Hao Zhang (hao062234@163.com)
 * @brief OS 任务创建和相关资源初始化
 * @version 0.1
 * @date 2026-04-17
 * 
 * @copyright Copyright (c) 2026
 * 
 */

#include "task_defines.h"

xTaskHandle xKeyTaskHandle;
xTaskHandle xMPU6050TaskHandle;
xTaskHandle xLedTaskHandle;
xTaskHandle Collect_MPU6050_DataTask_Handler;
QueueHandle_t xQueue_Key;
QueueHandle_t xQueue_Led;
SemaphoreHandle_t xBinarySem_Key = NULL;
SemaphoreHandle_t xMutex_Uart = NULL;
static void Task_create(void)
{
    BaseType_t status;
    status = xTaskCreate(App_KeyTask, "KeyTask", 128, NULL, 0, &xKeyTaskHandle);
    if (status != pdPASS)
    {
       
    }
#ifdef COLLECT_MPU_DATA
    status = xTaskCreate(Collect_MPU6050_DataTask, "Collect_MPU6050_DataTask", 128 * 10, NULL, 0, &Collect_MPU6050_DataTask_Handler);
    if (status != pdPASS)
    {
        
    }
#else
    status = xTaskCreate(App_MPU6050Task, "App_MPU6050Task", 128 * 10, NULL, 0, &xMPU6050TaskHandle);
    if (status != pdPASS)
    {
        
    }
#endif
    status = xTaskCreate(App_LedTask, "LedTask", 128, NULL, 0, &xLedTaskHandle);
    if (status != pdPASS)
    {
       
    }
}


static void Queue_Create(void)
{
	  xQueue_Led = xQueueCreate(5, 5);
	  if (xQueue_Led != NULL)
	  {
		
	  }
	  else
	  {
		  
	  }
	  xQueue_Key = xQueueCreate(5, 5);
	  if (xQueue_Key != NULL)
	  {
		  
	  }
	  else
	  {
		 
	  }
}


static void Semaphore_Create(void)
{
	
	  xBinarySem_Key = xSemaphoreCreateBinary();
	  if ((xBinarySem_Key != NULL))
	  {
		  
	  }
	  else
	  {
		  
	  }

	  xMutex_Uart = xSemaphoreCreateMutex();
	  if (xMutex_Uart != NULL)
	  {
		  
	  }
	  else
	  {
		  
	  }
}
/**
 * @brief 初始化 RTOS
 * 
 */
void RTOS_Init(void)
{
    Queue_Create();
    Semaphore_Create();
    Task_create();
	
}


