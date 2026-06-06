
#ifndef __BOOT_FLASH_H
#define __BOOT_FLASH_H

#ifdef __cplusplus
extern "C"
{
#endif

#include "comm.h"

#include "stm32f4xx_hal.h"

/**
 * @brief 擦除App区域全部Flash页 (页8~29)
 * @return 0=成功, -1=失败
 */
int32_t Boot_Flash_EraseApp(void);

/**
 * @brief 写64字节数据到指定Flash地址
 * @param addr  目标地址 (必须8字节对齐, 必须在App区域内)
 * @param data  数据指针 (64字节)
 * @param len   数据长度 (必须=64)
 * @return 0=成功, -1=失败
 */
int32_t Boot_Flash_Write(uint32_t addr, const uint8_t *data, uint32_t len);
uint32_t METADATA_Flash_write(uint32_t addr, const uint8_t *data, uint32_t len);

#ifdef __cplusplus
}
#endif

#endif /* __BOOT_FLASH_H */
