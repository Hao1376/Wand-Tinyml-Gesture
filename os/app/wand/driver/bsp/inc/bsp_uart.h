/* bsp_uart.h */
#ifndef _BSP_UART_H
#define _BSP_UART_H

#include "stm32f4xx_hal.h"
#include <stdbool.h>
#include <stdint.h>

/* ============================================================
 *  UART 结构体
 * ============================================================ */
typedef struct UART {
  UART_HandleTypeDef *huart;

  /* ---- 方法 ---- */
  void (*init)(struct UART *uart);
  void (*send)(struct UART *uart, uint8_t *data, uint16_t size);
  void (*send_string)(struct UART *uart, char *str);

  /* 接收相关 */
  bool      (*receive_ready)(struct UART *uart);
  uint8_t   (*receive_byte)(struct UART *uart,uint32_t timeout_ms); /* 加上 timeout_ms */

  /* 中断接收 */
  void      (*start_it_recv)(struct UART *uart,uint8_t *buf, uint16_t size);
} UART, *pUART;

/* ============================================================
 *  BSP 层 API
 * ============================================================ */

/* 基础操作 */
void BSP_UART_Init(UART *uart);
void BSP_UART_Send(UART *uart, uint8_t *data, uint16_t size);
void BSP_UART_Send_String(UART *uart, char *str);

/* 接收 — 轮询模式 */
bool BSP_UART_Receive_Ready(UART *uart);
uint8_t BSP_UART_Receive_Byte(UART *uart, uint32_t timeout_ms);

/* 接收 — 中断模式 */
void BSP_UART_Start_IT_Receive(UART *uart, uint8_t *buf, uint16_t size);

#endif // _BSP_UART_H
