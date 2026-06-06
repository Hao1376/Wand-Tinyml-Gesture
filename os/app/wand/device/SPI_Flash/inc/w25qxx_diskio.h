/**
 * @file w25qxx_diskio.h
 * @brief FatFs ↔ W25Qxx 胶水层头文件
 *
 * 使用方式（在 app 初始化时调用一次）：
 *
 *   char flash_path[4];
 *   FATFS flash_fs;
 *
 *   FATFS_LinkDriver(&W25Qxx_Driver, flash_path);
 *   f_mount(&flash_fs, flash_path, 1);
 *
 *   // 首次使用需格式化（FatFs >= R0.15 用 f_mkfs，需开启 FF_USE_MKFS = 1）
 *   // BYTE work[FF_MAX_SS];
 *   // f_mkfs(flash_path, 0, work, sizeof(work));
 */

#ifndef _W25QXX_DISKIO_H_
#define _W25QXX_DISKIO_H_

#include "ff_gen_drv.h"

/**
 * @brief  FatFs 驱动表，传给 FATFS_LinkDriver() 使用
 */
extern const Diskio_drvTypeDef W25Qxx_Driver;

#endif /* _W25QXX_DISKIO_H_ */
