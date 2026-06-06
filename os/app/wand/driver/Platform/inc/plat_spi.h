#ifndef _PLAT_SPI_H_
#define _PLAT_SPI_H_

#include "bsp_spi.h"

// 声明外部 SPI 设备实例（供其他模块使用）
extern SPI_Interface Flash_SPI;

// 板级初始化函数
void Flash_SPI_Config(void);

// 便捷宏定义
#define FLASH_CS_SELECT(active) Flash_SPI.cs_select(&Flash_SPI, active)
#define FLASH_WRITE(data, len) Flash_SPI.write(&Flash_SPI, data, len, 100)
#define FLASH_READ(buf, len) Flash_SPI.read(&Flash_SPI, buf, len, 100)
#define FLASH_TRANSFER(tx, rx, len) Flash_SPI.transfer(&Flash_SPI, tx, rx, len, 100)

#endif