#ifndef __TRANSPORT_UART_H
#define __TRANSPORT_UART_H

#include "comm.h"
#include "dma.h"
#include "ota_transport.h"
#include "stm32f4xx_hal.h"
#include "usart.h"

/* ======================== 配置 ======================== */

/* 帧格式常量 */
#define FRAME_HEAD BOOT_UART_FRAME_HEAD                      /* 0xAA */
#define FRAME_TAIL BOOT_UART_FRAME_TAIL                      /* 0x55 */
#define FRAME_MAX_SIZE (1 + 1 + 1 + OTA_PACKET_SIZE + 1 + 1) /* 69字节 */

/* ======================== 硬件实例 ======================== */

extern UART_HandleTypeDef huart2;
extern UART_HandleTypeDef huart1;
extern DMA_HandleTypeDef hdma_usart2_rx;
/* ======================== 内部状态 ======================== */

static volatile OTA_Status_t ota_status = OTA_STATUS_READY;
static volatile uint8_t cmd_pending = 0;
static  uint8_t cmd_code = 0;
static  uint8_t cmd_data[OTA_PACKET_SIZE];
static  uint8_t rx_buf[FRAME_MAX_SIZE];

#endif