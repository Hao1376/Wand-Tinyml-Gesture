/**
 ******************************************************************************
 * @file    boot_flash.c
 * @author  Hao Zhang <hao062234@163.com>
 * @brief   Bootloader Flash 操作实现文件
 * @version V1.0
 * @date    2026-04-09
 *
 * Detailed description:
 *   - 本文件实现了 Bootloader 的 Flash 操作功能，包括擦除、写入和校验。
 *   - 主要功能包括根据 OTA 元数据选择擦除区域、写入应用程序和元数据，以及回读验证。
 ******************************************************************************
 */

#include "boot_flash.h"

extern boot_metadata_t g_newOTA_meta;


/* 清除Flash所有错误标志 (直接操作SR寄存器) */
static inline void flash_clear_errors(void)
{
  __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_OPERR | FLASH_FLAG_WRPERR |
                         FLASH_FLAG_PGAERR | FLASH_FLAG_PGPERR |
                         FLASH_FLAG_PGSERR);
}

static void flash_zone_select(void)
{
  APP_Sectors_Activate = UNUSED_SECTOR; // 初始化默认状态

  switch (g_newOTA_meta.active_slot) 
  {
    case 0:
      APP_Sectors_Activate = APP_A_SECTOR;
      break;

    case 1:
      if (g_newOTA_meta.magic == BOOT_STRUCT_MAGIC)
     {
        APP_Sectors_Activate = APP_BACKUP_SECTOR;
      }
      break;

    default:
      APP_Sectors_Activate = UNUSED_SECTOR;
      break;
  }
}
int32_t Boot_Flash_EraseApp(void)
{
    /*Hal库对Flash的必要初始化*/
    HAL_StatusTypeDef status;
    FLASH_EraseInitTypeDef erase = {0};
    uint32_t sector_error = 0xFFFFFFFF;

    /*解锁FLASH*/
    if (HAL_FLASH_Unlock() != HAL_OK)
    {
      // 解锁失败了 也要试一下锁上
      HAL_FLASH_Lock();
      return BOOT_ERROR;
    }

    /* 清除Flash所有错误标志 */
    flash_clear_errors();
    if (force_ota)
    {
        APP_Sectors_Activate = WEIGHTS_SECTOR;
    }
    else 
    {
       /*现在为OTA流程 我要检测是否有向g_newOTA_meta写入结构体,都有魔数了，那说明这个结构体是新写的，就不做crc的校验 */
      if (g_newOTA_meta.magic != BOOT_STRUCT_MAGIC)
      {
        HAL_FLASH_Lock();
        return BOOT_ERROR;
      }
      /*根据写入的g_newOTA_meta.active_slot来决定删除哪个扇区*/
      flash_zone_select();
    }

    /*FLASH_EraseInitTypeDef 结构体赋值*/
    erase.TypeErase = FLASH_TYPEERASE_SECTORS; //  按扇区擦除（唯一可行方式）
    erase.Sector = APP_Sectors_Activate;       //  起始扇区
    erase.NbSectors = APP_Sectors_COUNT;       //  擦除 1个扇区（5）
    erase.VoltageRange = FLASH_VOLTAGE_RANGE_3; // 通常用 RANGE_3
    status = HAL_FLASHEx_Erase(&erase, &sector_error);

      /* 锁定FLASH */
    HAL_FLASH_Lock();

    return (status == HAL_OK) ? BOOT_OK : BOOT_ERROR;
}





/**
 * @brief 写FLASH
 * 
 * @param addr 
 * @param data 
 * @param len 
 * @return int32_t 
 */
int32_t Boot_Flash_Write(uint32_t addr, const uint8_t *data, uint32_t len) 
{
    HAL_StatusTypeDef status;
    if ((addr & 0x03) != 0)
        return -1;
    if (data == NULL || len == 0)
        return -1;
    status = HAL_FLASH_Unlock();
    if (status != HAL_OK)
        return -1;

    for (uint32_t i = 0; i < len; i += 4)
    {
        uint32_t word = 0;
        for (uint32_t j = 0; j < 4; j++)
        {
        uint8_t byte_val = (i + j < len) ? data[i + j] : 0xFF;
        word |= ((uint32_t)byte_val) << (j * 8);
        }

        status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr + i, word);
        if (status != HAL_OK)
        {
        uint32_t error = HAL_FLASH_GetError();
        (void)error;
        HAL_FLASH_Lock();
        return -1;
        }
    }

    HAL_FLASH_Lock();

    /* 回读验证 */
    for (uint32_t i = 0; i < len; i++)
    {
        if (*(volatile uint8_t *)(addr + i) != data[i])
        {
        return -1;
        }
    }

    return 0;
}

uint32_t METADATA_Flash_write(uint32_t addr, const uint8_t *data, uint32_t len)
{
    HAL_StatusTypeDef status;
    if ((addr & 0x03) != 0)
        return -1;
    if (data == NULL || len == 0)
        return -1;
    status = HAL_FLASH_Unlock();
    if (status != HAL_OK)
        return -1;

    for (uint32_t i = 0; i < len; i += 4)
    {
        uint32_t word = 0;
        for (uint32_t j = 0; j < 4; j++)
        {
        uint8_t byte_val = (i + j < len) ? data[i + j] : 0xFF;
        word |= ((uint32_t)byte_val) << (j * 8);
        }

        status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr + i, word);
        if (status != HAL_OK)
        {
        uint32_t error = HAL_FLASH_GetError();
        (void)error;
        HAL_FLASH_Lock();
        return -1;
        }
    }

    HAL_FLASH_Lock();

    /* 回读验证 */
    for (uint32_t i = 0; i < len; i++)
    {
        if (*(volatile uint8_t *)(addr + i) != data[i])
        {
        return -1;
        }
    }

    return 0;
}

