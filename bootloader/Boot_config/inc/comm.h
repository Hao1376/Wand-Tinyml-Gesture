#ifndef _COMM_H_
#define _COMM_H_

/* ----------------------------标准头文件---------------------------    */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
/* ----------------------------自定义头文件---------------------------    */
#include "bootloader_config.h"

/* ----------------------------功能函数-------------------------------    */
extern uint32_t crc32(const uint8_t *data, size_t len);
extern uint8_t crc8(const uint8_t *data, uint16_t len);


/* ----------------------------全局参数-------------------------------    */
extern uint32_t ACTIVE_APP_ADDR;
extern uint32_t ACTIVE_APP_SIZE;
extern uint32_t APP_Sectors_COUNT;
extern bool force_ota;
extern bool g_key_pressed;
extern uint32_t APP_Sectors_Activate;
// 单条元数据记录（全量快照）
typedef struct {
  uint32_t log_index;    // 日志序号
  uint32_t magic;        // 魔数 (0xB007B007 或 0x0A7A0A7A)
  uint32_t version_a;    // Slot A 版本号（如 0x010203 = v1.2.3）
  uint32_t version_b;    // Slot B 版本号
  uint32_t active_slot;  // 当前激活的 slot: 0=SlotA, 1=SlotB
  uint32_t crc32_a;      // Slot A 固件 CRC32
  uint32_t crc32_b;      // Slot B 固件 CRC32
  uint32_t a_size;       // Slot A 固件大小（字节）
  uint32_t b_size;       // Slot B 固件大小（字节）
  uint32_t struct_crc32; // 本结构体 CRC32（校验范围：从 version_a 到 b_size）
} __attribute__((packed, aligned(4))) boot_metadata_t;

#define BOOT_OK 1
#define BOOT_ERROR 0
/* ----------------------------宏开关---------------------------------    */
#define DEBUG_PRINT 1 // 1=启用调试打印（在 transport_uart.c 中配置 USART 和 printf
    // 重定向），0=禁用

#endif /* _COMM_H_ */