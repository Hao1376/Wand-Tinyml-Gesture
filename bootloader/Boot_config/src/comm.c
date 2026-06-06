
/**
 ******************************************************************************
 * @file    comm.c
 * @author  Hao Zhang <hao062234@163.com>
 * @brief   公共函数与全局变量模块实现文件
 * @version V1.0
 * @date    2026-04-11
 *
 * Detailed description:
 *   - 本文件实现了 Bootloader 项目中使用的公共函数和全局变量。
 *   - 包括 CRC32 和 CRC8 校验函数，以及 OTA 模式相关的全局变量。
 *   - 这些函数和变量被 Bootloader 的多个模块调用，提供了基础的功能支持。
 ******************************************************************************
 */



#include "comm.h"

/* ======================== CRC32 (固件检验) ======================== */

// uint8_t 指向一个byte （字节）8 位
uint32_t crc32(const uint8_t *data, size_t len) {
  uint32_t crc = 0xFFFFFFFF;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (int j = 0; j < 8; j++) {
      if (crc & 1) {
        crc = (crc >> 1) ^ 0xEDB88320;
      } else {
        crc >>= 1;
      }
    }
  }
  return crc ^ 0xFFFFFFFF; // 注意：有些实现不加这一步，但 zlib 加了
}

/* ======================== CRC8 (包检验) ======================== */

uint8_t crc8(const uint8_t *data, uint16_t len) {
  uint8_t crc = 0x00;
  for (uint16_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (uint8_t j = 0; j < 8; j++) {
      if (crc & 0x80)
        crc = (crc << 1) ^ 0x07;
      else
        crc <<= 1;
    }
  }
  return crc;
}


/* ======================== 全局变量 ============================ */
uint32_t ACTIVE_APP_ADDR = APP_A_START_ADDR;   //启动app的地址 这里只是为了防止破坏其他地区
uint32_t ACTIVE_APP_SIZE = 1;   //app的大小，OTA写入时会检查地址边界，启动app时会校验crc32，所以这两个值必须正确设置

/* 默认 Slot A 占用 5 个扇区，Slot B 占用 6 个扇区（根据实际分区调整） */
uint32_t APP_Sectors_COUNT = 1;                               // app占用的扇区数量，擦除时会用到，必须正确设置
uint32_t APP_Sectors[2] = {APP_A_SECTOR, APP_BACKUP_SECTOR};  // app所在扇区列表，擦除时会用到，必须正确设置
uint32_t APP_Sectors_Activate; //当前激活的扇区，擦除时会用到，必须正确设置 这里先设置为一个无效值，擦除函数会根据 g_newOTA_meta.active_slot 来设置它的值
bool force_ota = false;                       //OTA强制标志，默认false，app可以通过写入特定值来设置为true，从而请求进入OTA模式,从此模式进入为权重OTA模式
volatile bool g_key_pressed = false;                   //按键中断标志，默认false，用户可以通过按键进入OTA模式
uint8_t backup_count=0;
