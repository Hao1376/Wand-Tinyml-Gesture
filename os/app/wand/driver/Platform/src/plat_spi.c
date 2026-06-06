#include "plat_spi.h"
#include "stm32f4xx_hal.h"

// SPI 外设句柄（内部静态，仅平台层使用）
static SPI_HandleTypeDef hspi1;

// 定义 SPI 接口实例
SPI_Interface Flash_SPI;

/**
 * @brief 板级 SPI 配置函数
 *
 * 硬件配置：
 *   SCK:  PB3    MISO: PB4    MOSI: PB5    CS: PB0 
 *
*/
void Flash_SPI_Config(void) {

    Flash_SPI.dev.hspi      = &hspi1;
    Flash_SPI.dev.alternate = GPIO_AF5_SPI1;

    Flash_SPI.dev.cs_pin.port   = GPIOB;   Flash_SPI.dev.cs_pin.pin  = GPIO_PIN_0;
    Flash_SPI.dev.sck_pin.port  = GPIOB;   Flash_SPI.dev.sck_pin.pin = GPIO_PIN_3;
    Flash_SPI.dev.miso_pin.port = GPIOB;   Flash_SPI.dev.miso_pin.pin= GPIO_PIN_4;
    Flash_SPI.dev.mosi_pin.port = GPIOB;   Flash_SPI.dev.mosi_pin.pin= GPIO_PIN_5;


    __HAL_RCC_SPI1_CLK_ENABLE();


    BSP_SPI_Init(&Flash_SPI);


    hspi1.Instance               = SPI1;
    hspi1.Init.Mode              = SPI_MODE_MASTER;
    hspi1.Init.Direction         = SPI_DIRECTION_2LINES;
    hspi1.Init.DataSize          = SPI_DATASIZE_8BIT;
    hspi1.Init.CLKPolarity       = SPI_POLARITY_LOW;
    hspi1.Init.CLKPhase          = SPI_PHASE_1EDGE;
    hspi1.Init.NSS               = SPI_NSS_SOFT;
    hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
    hspi1.Init.FirstBit          = SPI_FIRSTBIT_MSB;
    hspi1.Init.TIMode            = SPI_TIMODE_DISABLE;
    hspi1.Init.CRCCalculation    = SPI_CRCCALCULATION_DISABLE;
    hspi1.Init.CRCPolynomial     = 10;
    HAL_SPI_Init(&hspi1);
}
