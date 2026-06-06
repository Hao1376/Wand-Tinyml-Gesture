/**
 * @file w25qxx.h
 * @brief W25Qxx SPI NOR Flash 设备层驱动
 *
 * 依赖：plat_spi.h（Flash_SPI 实例 + 便捷宏）
 *
 * 关键参数（W25Q16，板上 2MB）：
 *   - 总容量  : 2 MB  = 2,097,152 bytes
 *   - 扇区    : 4 KB  = 512 个扇区（sector erase 最小单元）
 *   - 块（64K): 64 KB = 32 个块（block erase）
 *   - 页      : 256 B = 8192 页（page program 最大 256 bytes/次）
 *   - SPI 模式: CPOL=0 CPHA=0（Mode 0）
 */

#ifndef _W25QXX_H_
#define _W25QXX_H_

#include <stdint.h>
#include <stddef.h>
#include "stm32f4xx_hal.h"
#include "plat_spi.h"

/* ------------------------------------------------------------------ */
/*  Flash 容量参数（W25Q16）                                            */
/* ------------------------------------------------------------------ */
#define W25Q16_CAPACITY_BYTES   (2UL * 1024UL * 1024UL)  /* 2 MB      */
#define W25Q16_SECTOR_SIZE      (4096U)                   /* 4 KB      */
#define W25Q16_SECTOR_COUNT     (512U)                    /* 512 扇区  */
#define W25Q16_PAGE_SIZE        (256U)                    /* 256 B/页  */
#define W25Q16_BLOCK_SIZE       (65536U)                  /* 64 KB     */
#define W25Q16_BLOCK_COUNT      (32U)

/* ------------------------------------------------------------------ */
/*  指令集                                                              */
/* ------------------------------------------------------------------ */
#define W25Q_CMD_WRITE_ENABLE       0x06
#define W25Q_CMD_WRITE_DISABLE      0x04
#define W25Q_CMD_READ_SR1           0x05
#define W25Q_CMD_READ_SR2           0x35
#define W25Q_CMD_WRITE_SR           0x01
#define W25Q_CMD_PAGE_PROGRAM       0x02
#define W25Q_CMD_QUAD_PAGE_PROGRAM  0x32
#define W25Q_CMD_BLOCK_ERASE_64K    0xD8
#define W25Q_CMD_BLOCK_ERASE_32K    0x52
#define W25Q_CMD_SECTOR_ERASE_4K    0x20
#define W25Q_CMD_CHIP_ERASE         0xC7
#define W25Q_CMD_ERASE_SUSPEND      0x75
#define W25Q_CMD_ERASE_RESUME       0x7A
#define W25Q_CMD_POWER_DOWN         0xB9
#define W25Q_CMD_READ_DATA          0x03
#define W25Q_CMD_FAST_READ          0x0B
#define W25Q_CMD_READ_JEDEC_ID      0x9F
#define W25Q_CMD_READ_UID           0x4B
#define W25Q_CMD_RELEASE_POWER_DOWN 0xAB

/* ------------------------------------------------------------------ */
/*  状态寄存器位                                                         */
/* ------------------------------------------------------------------ */
#define W25Q_SR1_BUSY  (1 << 0)   /* 写/擦除忙标志 */
#define W25Q_SR1_WEL   (1 << 1)   /* 写使能锁存    */

/* ------------------------------------------------------------------ */
/*  超时（以 HAL_Delay 单位，ms）                                       */
/* ------------------------------------------------------------------ */
#define W25Q_TIMEOUT_SECTOR_ERASE_MS   400U
#define W25Q_TIMEOUT_BLOCK_ERASE_MS   2000U
#define W25Q_TIMEOUT_CHIP_ERASE_MS   50000U
#define W25Q_TIMEOUT_WRITE_MS           10U

/* ------------------------------------------------------------------ */
/*  返回码                                                              */
/* ------------------------------------------------------------------ */
typedef enum {
    W25Q_OK      = 0,
    W25Q_ERROR   = 1,
    W25Q_TIMEOUT = 2,
    W25Q_BUSY    = 3,
} W25Q_Status;

/* ------------------------------------------------------------------ */
/*  公开 API                                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief  初始化 Flash（读 JEDEC ID 验证芯片在线）
 * @return W25Q_OK / W25Q_ERROR
 */
W25Q_Status W25Qxx_Init(void);

/**
 * @brief  读取 JEDEC ID（3 字节：Manufacturer + Memory Type + Capacity）
 * @param  id  [out] 至少 3 字节的缓冲区
 */
void W25Qxx_ReadJEDECID(uint8_t id[3]);

/**
 * @brief  读任意长度数据
 * @param  addr   字节地址（0 ~ 2MB-1）
 * @param  buf    读出缓冲区
 * @param  len    字节数
 */
W25Q_Status W25Qxx_Read(uint32_t addr, uint8_t *buf, uint32_t len);

/**
 * @brief  写任意长度数据（自动跨页处理，调用前不需要手动擦除）
 * @note   写之前必须保证目标区域已擦除（Flash 只能 1→0）
 *         建议配合 FatFs 使用，由上层管理擦除
 */
W25Q_Status W25Qxx_Write(uint32_t addr, const uint8_t *buf, uint32_t len);

/**
 * @brief  扇区擦除（4 KB，最小擦除单元）
 * @param  sector_addr  扇区起始地址（须 4KB 对齐，或传入扇区内任意地址均可）
 */
W25Q_Status W25Qxx_EraseSector(uint32_t sector_addr);

/**
 * @brief  块擦除（64 KB）
 */
W25Q_Status W25Qxx_EraseBlock64K(uint32_t block_addr);

/**
 * @brief  全片擦除（慢！约 20~100s，避免频繁调用）
 */
W25Q_Status W25Qxx_EraseChip(void);

/**
 * @brief  等待 Flash 空闲（内部轮询 BUSY 位）
 * @param  timeout_ms  最长等待 ms
 */
W25Q_Status W25Qxx_WaitBusy(uint32_t timeout_ms);

/**
 * @brief  进入掉电模式（降功耗）
 */
void W25Qxx_PowerDown(void);

/**
 * @brief  从掉电模式唤醒
 */
void W25Qxx_ReleasePowerDown(void);

#endif /* _W25QXX_H_ */
