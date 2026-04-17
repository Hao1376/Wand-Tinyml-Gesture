#ifndef __OTA_TRIGGER_H
#define __OTA_TRIGGER_H

#include "plat_uart.h"
#include "stm32f4xx_hal.h"

extern uint8_t uart_rx_buf[4];
#define FRAME_HEAD 0xAA
#define FRAME_TAIL 0x55
#define BOOT_TRIGGER_CMD 0xBB
#define BOOT_REQUEST_ADDR ((volatile uint32_t *)0x2001FC00u)
#define BOOT_REQUEST_MAGIC 0xB007B007u

void App_UART_BootTrigger_Init(void);
void Boot_Trigger_EnterBootloader(void);
void App_UART_CheckBootTrigger(const uint8_t *data, uint16_t len);

#endif