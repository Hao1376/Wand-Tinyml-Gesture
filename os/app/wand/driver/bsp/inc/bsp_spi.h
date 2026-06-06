#ifndef _BSP_SPI_H
#define _BSP_SPI_H

#include"stm32f4xx_hal.h"
#include "bsp_gpio.h"

typedef struct {
    SPI_HandleTypeDef* hspi;
    BSP_GPIO cs_pin;       // 片选引脚（如 PB0，推挽输出）
    BSP_GPIO sck_pin;      // SCK 引脚（如 PB3，复用 AF5）
    BSP_GPIO miso_pin;     // MISO 引脚（如 PB4，复用 AF5）
    BSP_GPIO mosi_pin;     // MOSI 引脚（如 PB5，复用 AF5）
    uint32_t alternate;    // SPI 复用功能号（如 GPIO_AF5_SPI1）
} SPI_Device;

typedef struct SPI_Interface {
  SPI_Device dev;

    HAL_StatusTypeDef (*init)(struct SPI_Interface* self);
    HAL_StatusTypeDef (*write)(struct SPI_Interface* self, const uint8_t* data, size_t len, uint32_t timeout_ms);
    HAL_StatusTypeDef (*read)(struct SPI_Interface* self, uint8_t* data, size_t len, uint32_t timeout_ms);
    HAL_StatusTypeDef (*transfer)(struct SPI_Interface* self, const uint8_t* tx, uint8_t* rx, size_t len, uint32_t timeout_ms);
    void              (*cs_select)(struct SPI_Interface* self, bool active);  // active = true 表示拉低 CS
} SPI_Interface,*pSPI_Interface;

// BSP 层函数声明
HAL_StatusTypeDef BSP_SPI_Init(pSPI_Interface self);
HAL_StatusTypeDef BSP_SPI_write(pSPI_Interface self, const uint8_t *data, size_t len,uint32_t timeout_ms);
HAL_StatusTypeDef BSP_SPI_read(pSPI_Interface self, uint8_t* data, size_t len, uint32_t timeout_ms);
HAL_StatusTypeDef BSP_SPI_transfer(pSPI_Interface self, const uint8_t* tx, uint8_t* rx, size_t len, uint32_t timeout_ms);
void BSP_SPI_cs_select(pSPI_Interface self, bool active);

#endif