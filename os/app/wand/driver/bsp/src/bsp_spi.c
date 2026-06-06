#include "bsp_spi.h"

HAL_StatusTypeDef BSP_SPI_Init(pSPI_Interface self) {
  if (self == NULL || self->dev.hspi == NULL) {
    return HAL_ERROR;
  }



  // CS 引脚：推挽输出，先拉高释放
  if (self->dev.cs_pin.port != NULL)
{
    BSP_GPIO_Init(&self->dev.cs_pin, BSP_GPIO_MODE_OUTPUT_PP);
    BSP_GPIO_Write(&self->dev.cs_pin, BSP_GPIO_HIGH);
}

  // SCK 引脚：复用推挽
  if (self->dev.sck_pin.port != NULL) {
    self->dev.sck_pin.alternate = (uint8_t)self->dev.alternate;
    BSP_GPIO_Init(&self->dev.sck_pin, BSP_GPIO_MODE_AF_PP);
  }

  // MISO 引脚：复用推挽
  if (self->dev.miso_pin.port != NULL) {
    self->dev.miso_pin.alternate = (uint8_t)self->dev.alternate;
    BSP_GPIO_Init(&self->dev.miso_pin, BSP_GPIO_MODE_AF_PP);
  }

  // MOSI 引脚：复用推挽
  if (self->dev.mosi_pin.port != NULL) {
    self->dev.mosi_pin.alternate = (uint8_t)self->dev.alternate;
    BSP_GPIO_Init(&self->dev.mosi_pin, BSP_GPIO_MODE_AF_PP);
  }


  self->init = BSP_SPI_Init;
  self->write = BSP_SPI_write;
  self->read = BSP_SPI_read;
  self->transfer = BSP_SPI_transfer;
  self->cs_select = BSP_SPI_cs_select;

  return HAL_OK;
}

HAL_StatusTypeDef BSP_SPI_write(pSPI_Interface self, const uint8_t* data, size_t len, uint32_t timeout_ms) {
    return HAL_SPI_Transmit(self->dev.hspi, (uint8_t*)data, len, timeout_ms);
}

HAL_StatusTypeDef BSP_SPI_read(pSPI_Interface self, uint8_t* data, size_t len, uint32_t timeout_ms) {
    return HAL_SPI_Receive(self->dev.hspi, data, len, timeout_ms);
}

HAL_StatusTypeDef BSP_SPI_transfer(pSPI_Interface self, const uint8_t* tx, uint8_t* rx, size_t len, uint32_t timeout_ms) {
    return HAL_SPI_TransmitReceive(self->dev.hspi, (uint8_t*)tx, rx, len, timeout_ms);
}

void BSP_SPI_cs_select(pSPI_Interface self, bool active) {
    if (self->dev.cs_pin.port != NULL) {
        BSP_GPIO_Write(&self->dev.cs_pin, active ? BSP_GPIO_LOW : BSP_GPIO_HIGH);
    }
}
