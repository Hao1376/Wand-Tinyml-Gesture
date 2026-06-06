#ifndef __OTA_TRANSPORT_H
#define __OTA_TRANSPORT_H

#ifdef __cplusplus
extern "C"
{
#endif

#include "comm.h"
#include "transport_uart.h"
#include "iwdg.h"
typedef struct
{
    uint8_t cmd;                   /* 命令码: OTA_CMD_ERASE/WRITE/VERIFY */
    uint8_t data[OTA_PACKET_SIZE]; /* 数据载荷 (WRITE时为64字节固件数据) */
    uint8_t valid;                 /* 1=有新命令, 0=无 */
} OTA_Command_t;

void Transport_Init(void);
void Transport_DeInit(void);
uint8_t Transport_Poll(OTA_Command_t *cmd);
void Transport_SetStatus(uint8_t status);

#ifdef __cplusplus
}
#endif

#endif /* __OTA_TRANSPORT_H */
