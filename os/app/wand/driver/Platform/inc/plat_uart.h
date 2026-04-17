#ifndef __PLAT_UART_H
#define __PLAT_UART_H

#include "bsp_uart.h"

// 直接映射到板子上的UART接口
extern UART UART_COM1; // 对应板子上的COM1/UART1
extern UART UART_COM2; // 对应板子上的COM2/UART2

void platform_uart_init(void);

#endif /* __PLAT_UART_H */