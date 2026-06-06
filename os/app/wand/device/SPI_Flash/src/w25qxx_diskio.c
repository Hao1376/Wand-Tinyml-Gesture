/**
 * @file w25qxx_diskio.c
 * @brief FatFs low-level diskio 实现，对接 W25Qxx 设备层
 *
 * 扇区映射策略：
 *   FatFs 扇区大小 = 4096 B（FF_MIN_SS = FF_MAX_SS = 512 时需改，见下注）
 *   Flash 扇区    = 4096 B  → 1:1 映射，sector N = 物理地址 N * 4096
 *
 * !!注意!!：
 *   当前 ffconf.h 里 FF_MIN_SS = FF_MAX_SS = 512。
 *   对 NOR Flash 来说用 512B 逻辑扇区会导致 FatFs 每次写 512B 都擦一整个
 *   4KB 物理扇区（极度损耗 + 极慢）。
 *
 *   推荐改法：把 ffconf.h 里两行改为：
 *       #define FF_MIN_SS   4096
 *       #define FF_MAX_SS   4096
 *   这样 FatFs 的最小读写单元就是 4KB，与 Flash 扇区 1:1，效率最好。
 *
 *   如果你非要保留 512B 扇区（例如兼容某些工具），下面的 diskio 实现需要
 *   做"读-改-写"（RMW）操作，复杂度和损耗会大幅增加。本文件以 4096B
 *   扇区为例实现，简洁高效。
 */

#include "w25qxx_diskio.h"
#include "w25qxx.h"
#include "diskio.h"

/* ------------------------------------------------------------------ */
/*  本驱动假设 FatFs 扇区大小 = W25Q16_SECTOR_SIZE = 4096 B            */
/*  如果你修改了 ffconf.h，这里也要对应调整                             */
/* ------------------------------------------------------------------ */
#define DISKIO_SECTOR_SIZE   W25Q16_SECTOR_SIZE        /* 4096 B      */
#define DISKIO_SECTOR_COUNT  W25Q16_SECTOR_COUNT       /* 512 扇区    */
#define DISKIO_BLOCK_SIZE    (W25Q16_BLOCK_SIZE / W25Q16_SECTOR_SIZE)  /* 16 扇区/块 */

/* ------------------------------------------------------------------ */
/*  内部状态                                                            */
/* ------------------------------------------------------------------ */
static volatile DSTATUS disk_status_flag = STA_NOINIT;

/* ------------------------------------------------------------------ */
/*  diskio 接口实现                                                     */
/* ------------------------------------------------------------------ */

static DSTATUS W25Qxx_disk_initialize(BYTE lun)
{
    (void)lun;

    if (W25Qxx_Init() == W25Q_OK) {
        disk_status_flag &= ~STA_NOINIT;   /* 清除未初始化标志 */
    } else {
        disk_status_flag = STA_NOINIT;
    }
    return disk_status_flag;
}

static DSTATUS W25Qxx_disk_status(BYTE lun)
{
    (void)lun;
    return disk_status_flag;
}

static DRESULT W25Qxx_disk_read(BYTE lun, BYTE *buff, DWORD sector, UINT count)
{
    (void)lun;

    if (disk_status_flag & STA_NOINIT) {
        return RES_NOTRDY;
    }
    if (buff == NULL || count == 0) {
        return RES_PARERR;
    }
    if ((sector + count) > DISKIO_SECTOR_COUNT) {
        return RES_PARERR;
    }

    uint32_t addr = sector * DISKIO_SECTOR_SIZE;
    uint32_t len  = count  * DISKIO_SECTOR_SIZE;

    if (W25Qxx_Read(addr, buff, len) != W25Q_OK) {
        return RES_ERROR;
    }
    return RES_OK;
}

static DRESULT W25Qxx_disk_write(BYTE lun, const BYTE *buff, DWORD sector, UINT count)
{
    (void)lun;

    if (disk_status_flag & STA_NOINIT) {
        return RES_NOTRDY;
    }
    if (buff == NULL || count == 0) {
        return RES_PARERR;
    }
    if ((sector + count) > DISKIO_SECTOR_COUNT) {
        return RES_PARERR;
    }

    for (UINT i = 0; i < count; i++) {
        uint32_t addr = (sector + i) * DISKIO_SECTOR_SIZE;

        /* 1. 先擦扇区（NOR Flash 写前必须擦） */
        if (W25Qxx_EraseSector(addr) != W25Q_OK) {
            return RES_ERROR;
        }
        /* 2. 写 4KB 数据（内部自动分页） */
        if (W25Qxx_Write(addr, buff + i * DISKIO_SECTOR_SIZE,
                         DISKIO_SECTOR_SIZE) != W25Q_OK) {
            return RES_ERROR;
        }
    }
    return RES_OK;
}

static DRESULT W25Qxx_disk_ioctl(BYTE lun, BYTE cmd, void *buff)
{
    (void)lun;

    if (disk_status_flag & STA_NOINIT) {
        return RES_NOTRDY;
    }

    DRESULT res = RES_ERROR;

    switch (cmd) {
    case CTRL_SYNC:
        /* SPI 阻塞传输，不需要额外同步 */
        res = RES_OK;
        break;

    case GET_SECTOR_COUNT:
        *(DWORD *)buff = DISKIO_SECTOR_COUNT;
        res = RES_OK;
        break;

    case GET_SECTOR_SIZE:
        *(WORD *)buff = DISKIO_SECTOR_SIZE;
        res = RES_OK;
        break;

    case GET_BLOCK_SIZE:
        /* 擦除块大小（单位：扇区），FatFs mkfs 时需要 */
        *(DWORD *)buff = DISKIO_BLOCK_SIZE;
        res = RES_OK;
        break;

    default:
        res = RES_PARERR;
        break;
    }

    return res;
}

/* ------------------------------------------------------------------ */
/*  驱动表（暴露给 ff_gen_drv）                                         */
/* ------------------------------------------------------------------ */
const Diskio_drvTypeDef W25Qxx_Driver = {
    .disk_initialize = W25Qxx_disk_initialize,
    .disk_status     = W25Qxx_disk_status,
    .disk_read       = W25Qxx_disk_read,
    .disk_write      = W25Qxx_disk_write,
    .disk_ioctl      = W25Qxx_disk_ioctl,
};
