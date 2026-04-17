/**
 ******************************************************************************
 * @file    ota_app.c
 * @author  Hao Zhang <hao062234@163.com>
 * @brief   OTA APP A_B区切换功能函数
 * @version V1.0
 * @date    2026-04-09
 *
 * Detailed description:
 *   - 本文件实现了 OTA APP 的 A/B 区切换功能，包括加载 metadata、验证 CRC、获取活动应用地址以及保存 metadata 到 Flash。
 *   - 主要功能包括根据 log_index 找到最新的 metadata 记录，确定当前活动的应用程序，并在 OTA 更新过程中管理 metadata 的写入和擦除。
 *   - 这些功能是 Bootloader OTA 流程的核心部分，确保了 OTA 更新的正确性和可靠性。
 ******************************************************************************
 */



#include "ota_app.h"
#include "comm.h"




__attribute__((section(".metadata"))) boot_metadata_t meta_array[8];
boot_metadata_t g_current_meta;   // 当前使用的 metadata 记录（全局变量） 这里不能赋值，因为它的值是从 Flash 读出来的，必须在运行时加载
boot_metadata_t g_newOTA_meta={0};//这里要赋初值，因为它的值是从上位机发送过来的，必须在运行时赋值

/*结构体初始值，仅使用一次*/
boot_metadata_t default_meta = {.log_index = 1,
                                .magic = 0xA007A007u,
                                .version_a = 1000,
                                .version_b = 0,
                                .active_slot = 0,
                                .crc32_a = 0,
                                .crc32_b = 0x2E4B9A83,
                                .a_size = 0,
                                .b_size = 88156,
                                .struct_crc32 = 0x15AD3153};

/**
 * @brief 计算结构体值的CRC32，保证结构体内数值的正确性
 * 
 * @param meta 
 * @return uint32_t 
 */
uint32_t Validate_metadata_crc(const boot_metadata_t *meta)
{
  if ((crc32((const uint8_t *)meta, offsetof(boot_metadata_t, struct_crc32))) ==meta->struct_crc32){return BOOT_OK;}
  else {return BOOT_ERROR;}        
}


/**
 * @brief 获取当前活动应用的地址和大小，并存入全局变量 ACTIVE_APP_ADDR 和 ACTIVE_APP_SIZE
 * 
 * @param meta 
 */

void get_active_app_address(const boot_metadata_t *meta) {
  if (meta->active_slot ? 0 : 1) // 0 启动 A，1 启动 B
  {
    ACTIVE_APP_ADDR = APP_A_START_ADDR;
    ACTIVE_APP_SIZE = meta->a_size;
  } else {
    ACTIVE_APP_ADDR = APP_BACKUP_START_ADDR;
    ACTIVE_APP_SIZE = meta->b_size;
  }
}

/**
 * @brief 加载 metadata结构体值到 RAM，并根据 log_index 找到最新的一条记录赋值给全局变量 g_current_meta（全局变量）
 *
 */

void Load_Metadata_To_RAM(void)
{
  uint32_t max_index = 0;
  uint32_t found_valid = 0;
  boot_metadata_t temp_record = {0};
  //我分配的8个位置，每个位置的log_index是递增的，所以只需要找到最大的log_index就行了，如果没有找到，说明是第一次启动，就用默认值
  for (int i = 0; i < 8; i++)
    {
        //从flash中读取到ram里进行操作，取结构体数组0到7的首地址值+大小存到temp
        memcpy(&temp_record, &meta_array[i], sizeof(boot_metadata_t));
        //不能为F是因为flash初始化 ，不能为0是我设定的
        if (temp_record.log_index != 0xFFFFFFFF && temp_record.log_index != 0)
        {
            if (temp_record.log_index >= max_index)
            {
                max_index = temp_record.log_index;
                g_current_meta = temp_record;
            }
            found_valid = 1;
        }
    }
  if (!found_valid)
    {
        memcpy(&g_current_meta, &default_meta, sizeof(boot_metadata_t));
        printf("No valid metadata found! Using default.\r\n");
    }
}

/*该函数在boot_flash中也被定义，但为防止交叉引用 这边直接定义一个静态版本 */
static inline void flash_clear_errors(void) {
  __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_OPERR | FLASH_FLAG_WRPERR |
                         FLASH_FLAG_PGAERR | FLASH_FLAG_PGPERR |
                         FLASH_FLAG_PGSERR);}


/**
 * @brief 擦除 metadata 区域,擦除前会检查是否有空位,如果没有才会执行擦除操作
 * 
 * @return int32_t 
 */
static int32_t Boot_Flash_EraseMetadata(void) {
  HAL_StatusTypeDef status;
  FLASH_EraseInitTypeDef erase = {0};
  uint32_t sector_error = 0xFFFFFFFF;

  status = HAL_FLASH_Unlock();
  if (status != HAL_OK)
    return BOOT_ERROR;

  flash_clear_errors();
  /* 擦除 metadata 区域 */
  erase.TypeErase = FLASH_TYPEERASE_SECTORS;  //  按扇区擦除（唯一可行方式）
  erase.Sector = METADATA_SECTOR;             //  起始扇区
  erase.NbSectors = METADATA_SECTORS_COUNT;   //  擦除 metadata 区域的扇区数
  erase.VoltageRange = FLASH_VOLTAGE_RANGE_3; // 通常用 RANGE_3
  status = HAL_FLASHEx_Erase(&erase, &sector_error);

  HAL_FLASH_Lock();

  return (status == HAL_OK) ? BOOT_OK : BOOT_ERROR;
}


/**
 * @brief 保存 metadata 到 Flash,实际上，只要启动app就会进来一次，index是一直增加的
 * 
 */
 
void Save_Metadata_To_Flash(void)
{
  // 如果不是初始值，那就是OTA流程赋值进来的，就正常运行，如果是初始值，那是我写死的默认值，说明是第一次启动，直接擦除写入就行，这样还能清理一次扇区
  // 直接比较结构体的crc32值就可以，全比一遍太耗时
  if(g_current_meta.struct_crc32 != default_meta.struct_crc32)
  {
    /* 1. 更新 log_index */
    g_current_meta.log_index++;
    
    /* 2. 计算 struct_crc32 */ /*如果是从OTA流程进来的 那么再算一遍也没什么 */
    g_current_meta.struct_crc32 = crc32((const uint8_t *)&g_current_meta, offsetof(boot_metadata_t, struct_crc32));

    for (int i = 0; i < 8; i++)
    {
        //有魔数，然后这个地方
      if ((meta_array[i].log_index == 0xFFFFFFFF ||meta_array[i].log_index == 0) &&
          meta_array[i].magic != BOOT_STRUCT_MAGIC)
        {
            /* 3. 找到第一个空白或无效的记录位置，写入 */
            Boot_Flash_Write((uint32_t)&meta_array[i], (uint8_t *)&g_current_meta, sizeof(boot_metadata_t));
            return;
        }
    }
  }
    /* 4. 如果没有空位，擦除整个 metadata 区域并写入到第一个位置 */
    /*这里负责将初始值写入flash的第一个位置，第二次启动将减少耗时 */
    if(Boot_Flash_EraseMetadata()==BOOT_OK)
    {
        METADATA_Flash_write((uint32_t)&meta_array[0], (uint8_t *)&g_current_meta, sizeof(boot_metadata_t));
    }
    else
    {
        printf("Failed to erase metadata sector!\r\n");
    }
}


/**
 * @brief 保存新的 metadata 到全局变量 g_newOTA_meta
 * @return uint32_t 保存结果，0 表示成功，非0 表示失败
 */
uint32_t Save_New_Metadata(const OTA_Command_t *cmd)
{
   memcpy(&g_newOTA_meta, cmd->data, sizeof(g_newOTA_meta));
    if(g_newOTA_meta.magic != BOOT_STRUCT_MAGIC)
    {
        return BOOT_ERROR;//魔数不对，拒绝写入
    }
    if (!Validate_metadata_crc(&g_newOTA_meta))
    {
      return BOOT_ERROR; // CRC 校验失败，拒绝写入
    }

    
    return BOOT_OK; // 成功
}


/**
 * @brief 计算 OTA App 的 CRC32 校验值
 * @return int32_t 校验结果，1 表示成功，0 表示失败
 */
int32_t Calculate_OTA_App_CRC32(void)
{
      // 这里不能直接初始化为0，因为crc32函数里第一行就对它进行了异或操作，如果初始化为0，那么第一次异或后就是data[0]的值了，这样就不对了，必须初始化为0xFFFFFFFF，这也是大多数CRC32实现的惯例
      //但是CRC32算法里面还是赋值了一遍FFFFFFFF，主要是为了代码的通用性，保险起见这里还是正常赋值
    uint32_t calc_crc32 = 0xFFFFFFFF;

    switch (g_newOTA_meta.active_slot)
    {
        case 0:
            calc_crc32 = crc32((const uint8_t *)ACTIVE_APP_ADDR, g_newOTA_meta.a_size);
            if(calc_crc32==g_newOTA_meta.crc32_a)
            {
                return BOOT_OK;//校验成功
            }
            else
            {
                return BOOT_ERROR;//校验失败
            }
            break;

        case 1:
            calc_crc32 = crc32((const uint8_t *)ACTIVE_APP_ADDR, g_newOTA_meta.b_size);
            if(calc_crc32==g_newOTA_meta.crc32_b)
            {
                return BOOT_OK;//校验成功
            }
            else
            {
                return BOOT_ERROR;//校验失败
            }
            break;
            default:
                return BOOT_ERROR;//active_slot值异常，校验失败
    }
}