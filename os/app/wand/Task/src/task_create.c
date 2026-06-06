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

#include "comm_config.h"
#include "task_defines.h"

xTaskHandle xKeyTaskHandle;
xTaskHandle GestureTaskHandle;
xTaskHandle xLedTaskHandle;
xTaskHandle Collect_MPU6050_DataTask_Handler;
QueueHandle_t xQueue_Key;
QueueHandle_t xQueue_Led;
SemaphoreHandle_t xBinarySem_Key = NULL;
SemaphoreHandle_t xMutex_Uart = NULL;

static void Task_create(void)
{
    DEBUG_EVENT_t debug = EVENT_OK;
    debug =(DEBUG_EVENT_t) xTaskCreate(App_KeyTask, "KeyTask", 128, NULL, 0, &xKeyTaskHandle);
    LOG_D("KeyTask Create %s", debug == pdPASS ? "OK" : "ERROR");

#ifdef COLLECT_MPU_DATA
    debug =(DEBUG_EVENT_t) xTaskCreate(Collect_MPU6050_DataTask, "Collect_MPU6050_DataTask",128 * 10, NULL, 1, &Collect_MPU6050_DataTask_Handler);
#else
    debug =(DEBUG_EVENT_t) xTaskCreate(GestureTask, "GestureTask", 256 * 10, NULL, 1, &GestureTaskHandle);
#endif
    LOG_D("MPU6050Task or Collect_MPU6050_DataTask Create %s", debug == pdPASS ? "OK" : "ERROR");

    debug =(DEBUG_EVENT_t) xTaskCreate(App_LedTask, "LedTask", 128, NULL, 1, &xLedTaskHandle);
    LOG_D("LedTask Create %s", debug == pdPASS ? "OK" : "ERROR");

    /* Flash + FatFs 任务（栈 512 字 = 2KB，不做大量文件操作时够用） */
    debug =(DEBUG_EVENT_t) xTaskCreate(App_FlashTask, "FlashTask", 512, NULL, 1, NULL);
    LOG_D("FlashTask Create %s", debug == pdPASS ? "OK" : "ERROR");

    __disable_irq();
}


static void Queue_Create(void)
{
    xQueue_Led = xQueueCreate(5, sizeof(uint8_t));
    LOG_D("xQueue_Led Create %s", (xQueue_Led != NULL) ? "OK" : "ERROR");
    xQueue_Key = xQueueCreate(5, sizeof(uint8_t));
    LOG_D("xQueue_Key Create %s", (xQueue_Key != NULL) ? "OK" : "ERROR");

}


static void Semaphore_Create(void)
{
    xBinarySem_Key = xSemaphoreCreateBinary();
    LOG_D("xBinarySem_Key Create %s", (xBinarySem_Key != NULL) ? "OK" : "ERROR");
    xMutex_Uart = xSemaphoreCreateMutex();
    LOG_D("xMutex_Uart Create %s", (xMutex_Uart != NULL) ? "OK" : "ERROR");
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

