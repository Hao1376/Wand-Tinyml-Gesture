/**
 * @file w25qxx.c
 * @brief W25Qxx SPI NOR Flash 设备层实现
 *
 * 架构层次：
 *   FatFs diskio (w25qxx_diskio.c)
 *       |
 *   设备层 (w25qxx.c)          
 *       |
 *   Platform 层 (plat_spi.c)   
 *       |
 *   BSP 层 (bsp_spi.c)        
 */

#include "w25qxx.h"

/* ------------------------------------------------------------------ */
/*  内部辅助：CS + 单字节命令                                           */
/* ------------------------------------------------------------------ */

/* 发送 1 字节命令（不需要数据相位） */
static inline void _cmd_only(uint8_t cmd)
{
    FLASH_CS_SELECT(true);//低
    FLASH_WRITE(&cmd, 1);//发
    FLASH_CS_SELECT(false);//高
}

/* 发送写使能命令 */
static inline void _write_enable(void)
{
    _cmd_only(W25Q_CMD_WRITE_ENABLE);
}

/**
 * @brief 外部接口
 * 
 * 
 */

W25Q_Status W25Qxx_Init(void)
{
    uint8_t id[3] = {0};
    W25Qxx_ReleasePowerDown();          /* 防止上电或复位后仍处于掉电状态 */
    HAL_Delay(1);                

    W25Qxx_ReadJEDECID(id);

    if (id[0] != 0xEF) {
        return W25Q_ERROR;
    }
    return W25Q_OK;
}

void W25Qxx_ReadJEDECID(uint8_t id[3])
{
    uint8_t cmd = W25Q_CMD_READ_JEDEC_ID;
    FLASH_CS_SELECT(true);
    FLASH_WRITE(&cmd, 1);
    FLASH_READ(id, 3);
    FLASH_CS_SELECT(false);
}

W25Q_Status W25Qxx_WaitBusy(uint32_t timeout_ms)
{
    uint8_t cmd  = W25Q_CMD_READ_SR1;
    uint8_t sr1  = 0;
    uint32_t tick = HAL_GetTick();

    FLASH_CS_SELECT(true);
    FLASH_WRITE(&cmd, 1);
    do {
        FLASH_READ(&sr1, 1);
        if (!(sr1 & W25Q_SR1_BUSY)) {
            FLASH_CS_SELECT(false);
            return W25Q_OK;
        }
    } while ((HAL_GetTick() - tick) < timeout_ms);

    FLASH_CS_SELECT(false);
    return W25Q_TIMEOUT;
}

W25Q_Status W25Qxx_Read(uint32_t addr, uint8_t *buf, uint32_t len)
{
    if (buf == NULL || len == 0) {
        return W25Q_ERROR;
    }

    uint8_t header[4];
    header[0] = W25Q_CMD_READ_DATA;
    header[1] = (uint8_t)(addr >> 16);
    header[2] = (uint8_t)(addr >>  8);
    header[3] = (uint8_t)(addr >>  0);

    FLASH_CS_SELECT(true);
    FLASH_WRITE(header, 4);
    FLASH_READ(buf, len);
    FLASH_CS_SELECT(false);

    return W25Q_OK;
}

/**
 * @brief  页编程（最多 256 字节，必须在同一页内）
 *         调用者负责保证 addr + len <= (addr | 0xFF) + 1
 */
static W25Q_Status _page_program(uint32_t addr, const uint8_t *buf, uint16_t len)
{
    _write_enable();

    uint8_t header[4];
    header[0] = W25Q_CMD_PAGE_PROGRAM;
    header[1] = (uint8_t)(addr >> 16);
    header[2] = (uint8_t)(addr >>  8);
    header[3] = (uint8_t)(addr >>  0);

    FLASH_CS_SELECT(true);
    FLASH_WRITE(header, 4);
    FLASH_WRITE(buf, len);
    FLASH_CS_SELECT(false);

    return W25Qxx_WaitBusy(W25Q_TIMEOUT_WRITE_MS);
}

W25Q_Status W25Qxx_Write(uint32_t addr, const uint8_t *buf, uint32_t len)
{
    if (buf == NULL || len == 0) {
        return W25Q_ERROR;
    }

    W25Q_Status ret = W25Q_OK;

    while (len > 0) {
        /* 计算本次最多能写到当前页末尾的字节数 */
        uint32_t page_offset   = addr & (W25Q16_PAGE_SIZE - 1);
        uint16_t write_size    = (uint16_t)(W25Q16_PAGE_SIZE - page_offset);
        if (write_size > len) {
            write_size = (uint16_t)len;
        }

        ret = _page_program(addr, buf, write_size);
        if (ret != W25Q_OK) {
            return ret;
        }

        addr += write_size;
        buf  += write_size;
        len  -= write_size;
    }

    return W25Q_OK;
}

W25Q_Status W25Qxx_EraseSector(uint32_t sector_addr)
{
    /* 对齐到 4KB 边界 */
    sector_addr &= ~(W25Q16_SECTOR_SIZE - 1);

    _write_enable();

    uint8_t header[4];
    header[0] = W25Q_CMD_SECTOR_ERASE_4K;
    header[1] = (uint8_t)(sector_addr >> 16);
    header[2] = (uint8_t)(sector_addr >>  8);
    header[3] = (uint8_t)(sector_addr >>  0);

    FLASH_CS_SELECT(true);
    FLASH_WRITE(header, 4);
    FLASH_CS_SELECT(false);

    return W25Qxx_WaitBusy(W25Q_TIMEOUT_SECTOR_ERASE_MS);
}

W25Q_Status W25Qxx_EraseBlock64K(uint32_t block_addr)
{
    block_addr &= ~(W25Q16_BLOCK_SIZE - 1);

    _write_enable();

    uint8_t header[4];
    header[0] = W25Q_CMD_BLOCK_ERASE_64K;
    header[1] = (uint8_t)(block_addr >> 16);
    header[2] = (uint8_t)(block_addr >>  8);
    header[3] = (uint8_t)(block_addr >>  0);

    FLASH_CS_SELECT(true);
    FLASH_WRITE(header, 4);
    FLASH_CS_SELECT(false);

    return W25Qxx_WaitBusy(W25Q_TIMEOUT_BLOCK_ERASE_MS);
}

W25Q_Status W25Qxx_EraseChip(void)
{
    _write_enable();
    _cmd_only(W25Q_CMD_CHIP_ERASE);
    return W25Qxx_WaitBusy(W25Q_TIMEOUT_CHIP_ERASE_MS);
}

void W25Qxx_PowerDown(void)
{
    _cmd_only(W25Q_CMD_POWER_DOWN);
    /* tDP = 3µs，最好给个小延时再操作 CS */
}

void W25Qxx_ReleasePowerDown(void)
{
    _cmd_only(W25Q_CMD_RELEASE_POWER_DOWN);
}
