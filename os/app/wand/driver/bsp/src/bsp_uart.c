
/**
 * @file bsp_uart.c
 * @author Hao Zhang (hao062234@163.com)
 * @brief bsp_uart.c 是 BSP 层 UART 驱动实现，提供 UART 初始化、发送、接收等接口
 * @version 0.1
 * @date 2026-04-17
 * 
 * @copyright Copyright (c) 2026
 * 
 */
#include "bsp_uart.h"


/**
 * @brief USART MSP 初始化
 * @note  引脚映射：
 *   USART1: PA9(TX), PA10(RX)  — 与 bootloader 一致
 *   USART2: PA2(TX), PA3(RX)
 */
void HAL_UART_MspInit(UART_HandleTypeDef *huart)
{
    GPIO_InitTypeDef gpio_init = {0};

    if (huart->Instance == USART1)
    {
        /*时钟 */
        __HAL_RCC_GPIOA_CLK_ENABLE();
        __HAL_RCC_USART1_CLK_ENABLE();

        /* ② 引脚: PA9(TX)+PA10(RX) AF7 */
        gpio_init.Pin       = GPIO_PIN_9 | GPIO_PIN_10;
        gpio_init.Mode      = GPIO_MODE_AF_PP;
        gpio_init.Pull      = GPIO_NOPULL;
        gpio_init.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
        gpio_init.Alternate = GPIO_AF7_USART1;
        HAL_GPIO_Init(GPIOA, &gpio_init);

        /* NVIC — 打印口不需要中断 */
    }
    else if (huart->Instance == USART2)
    {
        /*时钟 */
        __HAL_RCC_GPIOA_CLK_ENABLE();
        __HAL_RCC_USART2_CLK_ENABLE();

        /*引脚: PA2(TX)+PA3(RX) AF7 */
        gpio_init.Pin       = GPIO_PIN_2 | GPIO_PIN_3;
        gpio_init.Mode      = GPIO_MODE_AF_PP;
        gpio_init.Pull      = GPIO_NOPULL;
        gpio_init.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
        gpio_init.Alternate = GPIO_AF7_USART2;
        HAL_GPIO_Init(GPIOA, &gpio_init);

        /* NVIC — 中断接收必须开 */
        /*HAL_NVIC_SetPriority(USART2_IRQn, 5, 0);
        HAL_NVIC_EnableIRQ(USART2_IRQn);*/
    }
}

/**
 * @brief USART MSP 反初始化
 */
void HAL_UART_MspDeInit(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1)
    {
        __HAL_RCC_USART1_CLK_DISABLE();
        HAL_GPIO_DeInit(GPIOA, GPIO_PIN_9 | GPIO_PIN_10);
    }
    else if (huart->Instance == USART2)
    {
        __HAL_RCC_USART2_CLK_DISABLE();
        HAL_NVIC_DisableIRQ(USART2_IRQn);
        HAL_GPIO_DeInit(GPIOA, GPIO_PIN_2 | GPIO_PIN_3);
    }
}


/* ============================================================
 *  初始化
 *  只调用 HAL_UART_Init()，
 *  具体的 GPIO/时钟/NVIC 配置在 HAL_UART_MspInit() 中完成
 * ============================================================ */
void BSP_UART_Init(pUART uart) {
  if ((uart != NULL) && (uart->huart != NULL)) {
    HAL_UART_Init(uart->huart);
  }
}

/* ============================================================
 *  发送 — 阻塞式（适合日志打印）
 *  USART1 作为打印口，阻塞发送即可，不需要 DMA
 * ============================================================ */
void BSP_UART_Send(pUART uart, uint8_t *data, uint16_t size) {
  if ((uart == NULL) || (uart->huart == NULL))
    return;
  HAL_UART_Transmit(uart->huart, data, size, HAL_MAX_DELAY);
}

void BSP_UART_Send_String(pUART uart, char *str) {
  if ((uart == NULL) || (uart->huart == NULL))
    return;
  uint16_t len = 0;
  while (str[len] != '\0')
    len++;
  if (len > 0)
    HAL_UART_Transmit(uart->huart, (uint8_t *)str, len, HAL_MAX_DELAY);
}

/* ============================================================
 *  接收 — 轮询模式（备用）
 *  Receive_Ready: 非阻塞检查是否有数据
 *  Receive_Byte: 带超时的阻塞读取
 * ============================================================ */

bool BSP_UART_Receive_Ready(pUART uart) {
  if ((uart == NULL) || (uart->huart == NULL))
    return false;
  /* 通过检查 RXNE 标志位判断是否有数据可读 */
  return (__HAL_UART_GET_FLAG(uart->huart, UART_FLAG_RXNE) != RESET);
}

uint8_t BSP_UART_Receive_Byte(pUART uart, uint32_t timeout_ms) {
  uint8_t byte = 0;
  if ((uart == NULL) || (uart->huart == NULL))
    return 0;
  /* 带超时，不会永久死等 */
  if (HAL_UART_Receive(uart->huart, &byte, 1, timeout_ms) != HAL_OK)
    return 0; /* 超时或错误返回 0 */
  return byte;
}

/* ============================================================
 *  接收 — 中断模式（USART2 使用）
 *  调用一次后，每次收到字节会自动触发 HAL_UART_RxCpltCallback()
 *  在回调中需要再次调用此函数以保持持续接收
 * ============================================================ */
void BSP_UART_Start_IT_Receive(pUART uart, uint8_t *buf, uint16_t size) {
  if ((uart == NULL) || (uart->huart == NULL))
    return;
  HAL_UART_Receive_IT(uart->huart, buf, size);
}
