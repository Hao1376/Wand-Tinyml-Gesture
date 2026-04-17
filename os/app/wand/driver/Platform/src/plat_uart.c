
/**
 * @file plat_uart.c
 * @author Hao Zhang (hao062234@163.com)
 * @brief 此处为串口的平台层实现，为上层提供接口
 * @version 0.1
 * @date 2026-04-17
 * 
 * @copyright Copyright (c) 2026
 * 
 */
#include "plat_uart.h"

UART_HandleTypeDef huart1;
UART_HandleTypeDef huart2;

/* DMA 句柄（ota_trigger.c 用到了 hdma_usart2_rx）*/
DMA_HandleTypeDef hdma_usart2_rx;

#define DEFINE_UART(name, hal_handle)                                          \
  UART name = {.huart = &(hal_handle),                                         \
               .init = BSP_UART_Init,                                          \
               .send = BSP_UART_Send,                                          \
               .send_string = BSP_UART_Send_String,                            \
               .receive_ready = BSP_UART_Receive_Ready,                        \
               .receive_byte = BSP_UART_Receive_Byte,                          \
               .start_it_recv = BSP_UART_Start_IT_Receive}

DEFINE_UART(UART_COM1, huart1);
DEFINE_UART(UART_COM2, huart2);



void platform_uart_init(void)
{
    /* ── COM1: USART1 日志打印口 ── */
    huart1.Instance          = USART1;
    huart1.Init.BaudRate     = 115200;
    huart1.Init.WordLength   = UART_WORDLENGTH_8B;
    huart1.Init.StopBits     = UART_STOPBITS_1;
    huart1.Init.Parity       = UART_PARITY_NONE;
    huart1.Init.Mode         = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;
    UART_COM1.init(&UART_COM1);   /* → BSP_UART_Init ->HAL_UART_Init → MspInit */

    /* ── COM2: USART2 中断通信口 ── */
    huart2.Instance          = USART2;
    huart2.Init.BaudRate     = 115200;
    huart2.Init.WordLength   = UART_WORDLENGTH_8B;
    huart2.Init.StopBits     = UART_STOPBITS_1;
    huart2.Init.Parity       = UART_PARITY_NONE;
    huart2.Init.Mode         = UART_MODE_TX_RX;
    huart2.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    huart2.Init.OverSampling = UART_OVERSAMPLING_16;
    UART_COM2.init(&UART_COM2);   /* → BSP_UART_Init → HAL_UART_Init → MspInit */
}
