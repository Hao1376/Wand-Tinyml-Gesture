#ifndef __BOOTLOADER_CONFIG_H__
#define __BOOTLOADER_CONFIG_H__

#ifdef __cplusplus
extern "C"
{
#endif
#include "stm32f4xx_hal.h"
/*============================================================================
 *                    1. FLASH 分区布局 (STM32F407VE, 512KB Flash)
 *
 *                    硬件扇区架构 (STM32F407VE):
 *                    - Sector 0-3: 16KB each  (0x0 - 0xF)
 *                    - Sector 4:   64KB       (0x10 - 0x1F)
 *                    - Sector 5-11: 128KB each (0x20 - 0x7F)
 *
 *                    分区策略说明:
 *                    - Bootloader: 占用前两个 16KB 扇区 (Sector 0-1)。
 *                    - METADATA:   占用一个 16KB 扇区 (Sector 2)。
 *                    - ERROR_MAIN: 占用一个 16KB 扇区 (Sector 3)。
 *                    - WEIGHTS:    占用整个 64KB 扇区 (Sector 4)。
 *                    - 应用区:     从 Sector 5 开始，严格对齐 128KB 边界。
 *
 *============================================================================
 * | Region       | Start Addr   | End Addr     | Size   | Occupied Sectors |
 * |--------------|--------------|--------------|--------|------------------|
 * | BOOTLOADER   | 0x08000000   | 0x08007FFF   | 32 KB  | 0 - 1            |
 * | METADATA     | 0x08008000   | 0x0800BFFF   | 16 KB  | 2                |
 * | ERROR_MAIN   | 0x0800C000   | 0x0800FFFF   | 16 KB  | 3                |
 * | WEIGHTS      | 0x08010000   | 0x0801FFFF   | 64 KB  | 4                |
 * | FLASH (App A)| 0x08020000   | 0x0803FFFF   | 128 KB | 5                |
 * | APP_BACKUP   | 0x08040000   | 0x0805FFFF   | 128 KB | 6                |
 * | TFLM_FRAME   | 0x08060000   | 0x0807FFFF   | 128 KB | 7                |
 *============================================================================*/

#define FLASH_BASE_ADDR 0x08000000
#define FLASH_TOTAL_SIZE 0x80000
#define FLASH_END_ADDR (FLASH_BASE_ADDR + FLASH_TOTAL_SIZE)

#define BOOT_START_ADDR 0x08000000
#define BOOT_SIZE 0x8000 /* 32KB */

#define METADATA_START_ADDR 0x08008000
#define METADATA_SIZE 0x4000 /* 16KB */
#define METADATA_END_ADDR (METADATA_START_ADDR + METADATA_SIZE)
#define METADATA_SECTOR FLASH_SECTOR_2
#define METADATA_SECTORS_COUNT 1

#define ERROR_MAIN_START_ADDR 0x0800C000
#define ERROR_MAIN_SIZE 0X4000
#define ERROR_MAIN_END_ADDR (ERROR_MAIN_START_ADDR + ERROR_MAIN_SIZE)
#define ERROR_MAIN_SECTOR FLASH_SECTOR_3
#define ERROR_MAIN_SECTORS_COUNT 1

#define WEIGHTS_START_ADDR 0x08010000
#define WEIGHTS_SIZE 0x10000 /* 64KB */
#define WEIGHTS_END_ADDR (WEIGHTS_START_ADDR + WEIGHTS_SIZE)
#define WEIGHTS_SECTOR FLASH_SECTOR_4
#define WEIGHTS_SECTORS_COUNT 1


#define APP_A_START_ADDR 0x08020000
#define APP_A_SIZE 0x20000 /* 128KB */
#define APP_A_END_ADDR (APP_A_START_ADDR + APP_A_SIZE)
#define APP_A_SECTOR FLASH_SECTOR_5
#define APP_A_SECTORS_COUNT 1


#define APP_BACKUP_START_ADDR 0x08040000
#define APP_BACKUP_SIZE 0x20000 /* 128KB */
#define APP_BACKUP_END_ADDR (APP_BACKUP_START_ADDR + APP_BACKUP_SIZE)
#define APP_BACKUP_SECTOR FLASH_SECTOR_6
#define APP_BACKUP_SECTORS_COUNT 1

#define TFLM_FRAME_START_ADDR 0x08060000
#define TFLM_FRAME_SIZE 0x20000 /* 128KB */
#define TFLM_FRAME_END_ADDR (TFLM_FRAME_START_ADDR + TFLM_FRAME_SIZE)
#define TFLM_FRAME_SECTOR FLASH_SECTOR_7
#define TFLM_FRAME_SECTORS_COUNT 1

#define SRAM_START 0x20000000u
#define SRAM_SIZE 0x20000u /* 128KB */

#define CCM_RAM_START 0x10000000u
#define CCM_RAM_SIZE 0x10000u /* 64KB */

#define UNUSED_SECTOR FLASH_SECTOR_11//只作为占位符
/*============================================================================
*                    2. App ←→ Bootloader 通信 (RAM通道)
*============================================================================*/
/* boot_request 地址放在主 SRAM 高地址保留区，供 App/Bootloader 软复位通信 */
#define BOOT_REQUEST_ADDR ((volatile uint32_t *)0x2001FC00u)
#define BOOT_REQUEST_WEIGHTS_MAGIC (0xB007B007u)   //App请求进入OTA模式的魔数（权重）
#define BOOT_STRUCT_MAGIC (0xA007A007u)            // 结构体魔数



/*============================================================================
 *                    3. 通信协议选择 (移植时修改这里)
 *============================================================================
 *   选择一种通信方式，取消对应注释:
 *   OTA_TRANSPORT_I2C   - I2C从机模式 (EEPROM Memory Read协议)
 *   OTA_TRANSPORT_UART  - UART (帧头+命令+数据+校验)
 *   OTA_TRANSPORT_SPI   - SPI从机模式
 *   OTA_TRANSPORT_CAN   - CAN/CAN-FD
 *============================================================================*/

//#define OTA_TRANSPORT_I2C 1
#define OTA_TRANSPORT_UART 2
//#define OTA_TRANSPORT_SPI 3
//#define OTA_TRANSPORT_CAN 4

#define OTA_TRANSPORT_SELECT OTA_TRANSPORT_UART /* ← 修改此行切换协议 */

/*============================================================================
 *                    4. OTA 命令/状态定义 (协议无关)
 *============================================================================*/

#define OTA_PACKET_SIZE 64    //发送的数据大小

/* OTA 命令码 */
#define OTA_CMD_ERASE           0xA0
#define OTA_CMD_STRUCT_WRITE    0xA1
#define OTA_CMD_WRITE           0xA2
#define OTA_CMD_VERIFY          0xA3

/* OTA 状态 */
typedef enum
{
    OTA_STATUS_READY = 0x00, /* 等待命令 */
    OTA_STATUS_BUSY = 0x01,  /* 正在处理命令 */
    OTA_STATUS_ERROR = 0x02, /* 命令处理失败 */
    OTA_STATUS_DONE = 0x03   /* OTA完成 (仅VERIFY成功时) */
} OTA_Status_t;


/*============================================================================
 *                    5. 协议特定参数
 *============================================================================*/

#if (OTA_TRANSPORT_SELECT == OTA_TRANSPORT_I2C)
#define BOOT_I2C_ADDR 0x55 /* OTA专用I2C从机地址 */
#endif

#if (OTA_TRANSPORT_SELECT == OTA_TRANSPORT_UART)
#define BOOT_UART_FRAME_HEAD 0xAA /* 帧头 */
#define BOOT_UART_FRAME_TAIL 0x55 /* 帧尾 */
#endif

#if (OTA_TRANSPORT_SELECT == OTA_TRANSPORT_CAN)
#define BOOT_CAN_RX_ID 0x7E0 /* 接收仲裁ID */
#define BOOT_CAN_TX_ID 0x7E8 /* 发送仲裁ID */
#endif

/* Bootloader 版本 */
#define BOOT_VERSION_STRING "V1.0.0"
#ifdef __cplusplus
}
#endif


#endif /* __BOOTLOADER_CONFIG_H */
