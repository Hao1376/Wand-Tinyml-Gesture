/**
 * @file plat_os.c
 * @author Hao Zhang (hao062234@163.com)
 * @brief 这里主要作为os与Plat层接口，与相关中断的回调函数的统一管理区域
 * @version 0.1
 * @date 2026-04-17
 * 
 * @copyright Copyright (c) 2026
 * 
 */


#include "plat_os.h"
#include "stm32f4xx_hal.h"



volatile uint32_t last_time=0;
/**
 * @brief 串口中断回调函数
 * 
 * @param huart 
 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
   if(huart->Instance == USART1)
   {
       /* 处理 USART1 接收完成事件 */
   }
   else if(huart->Instance == USART2)
   {

         /* 例如：调用 App_UART_CheckBootTrigger() 解析接收到的数据 */
         App_UART_CheckBootTrigger(uart_rx_buf, 4);

         /* 再次启动接收中断，保持持续接收 */
         App_UART_BootTrigger_Init();
   }
}
/**
 * @brief 按键中断回调函数
 * 
 * @param GPIO_Pin 
 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    if(GPIO_Pin == GPIO_PIN_3)
    {
        //暂不作实现
    }
    else if(GPIO_Pin == GPIO_PIN_4)
    {
        last_time=HAL_GetTick();
        xSemaphoreGiveFromISR(xBinarySem_Key, &xHigherPriorityTaskWoken);
    }
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}