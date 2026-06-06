#include "plat_i2c.h"
#include "bsp_i2c.h"

DMA_HandleTypeDef g_dma_i2c1_tx;

/**
 * @brief MPU6050 的 I2C 配置（纯轮询，不需要 DMA）
 */
BSP_I2C MPU6050_I2C = {
    .instance = I2C1,
    .pins =
        {.SDA = {.port = GPIOB, .pin = GPIO_PIN_7, .alternate = GPIO_AF4_I2C1},
         .SCL = {.port = GPIOB, .pin = GPIO_PIN_6, .alternate = GPIO_AF4_I2C1}},
    .speed = Fast_Mode,
    .duty = BSP_I2C_DUTY_2_1,
    .own_address = 0x10,
    .hdma_rx    =NULL,
    .hdma_tx    =NULL,
    .init        = BSP_I2C_Init,
    .read        = BSP_I2C_Read,
    .write       = BSP_I2C_Write,
    .no_reg_write = BSP_I2C_Master_Transmit,
    .no_reg_read = BSP_I2C_Master_Receive,
    .is_ready    = BSP_I2C_IsReady,
    .deinit      = BSP_I2C_DeInit,
    .dma_master_write = BSP_I2C_Transmit_DMA,
    .dma_master_read = BSP_I2C_Receive_DMA
};

/**
 * @brief OLED 的 I2C 配置（需要DMA）只需要写数据 不需要读数据，不初始化rx
 */
BSP_I2C OLED_I2C = {
    .instance = I2C2,
    .pins = {.SDA = {.port = GPIOB,
                     .pin = GPIO_PIN_11,
                     .alternate = GPIO_AF4_I2C2},
             .SCL = {.port = GPIOB,
                     .pin = GPIO_PIN_10,
                     .alternate = GPIO_AF4_I2C2}},
    .speed = Fast_Mode,
    .duty = BSP_I2C_DUTY_2_1,
    .own_address = 0x10,
    .hdma_tx = &g_dma_i2c1_tx,
    .hdma_rx = NULL,
    .init = BSP_I2C_Init,
    .read = BSP_I2C_Read,
    .write = BSP_I2C_Write,
    .no_reg_write = BSP_I2C_Master_Transmit,
    .no_reg_read = BSP_I2C_Master_Receive,
    .is_ready = BSP_I2C_IsReady,
    .deinit = BSP_I2C_DeInit,
    .dma_master_write = BSP_I2C_Transmit_DMA,
    .dma_master_read = BSP_I2C_Receive_DMA
};

/**
 * @brief DMA结构体初始化代码
 */
void OLED_DMA_Init(void)
{
    if (OLED_I2C.hdma_tx != NULL) {
        OLED_I2C.hdma_tx->Instance = DMA1_Stream6;
        OLED_I2C.hdma_tx->Init.Channel = DMA_CHANNEL_5;
        OLED_I2C.hdma_tx->Init.Direction = DMA_MEMORY_TO_PERIPH;
        OLED_I2C.hdma_tx->Init.PeriphInc = DMA_PINC_DISABLE;
        OLED_I2C.hdma_tx->Init.MemInc = DMA_MINC_ENABLE;
        OLED_I2C.hdma_tx->Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
        OLED_I2C.hdma_tx->Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
        OLED_I2C.hdma_tx->Init.Mode = DMA_NORMAL;
        OLED_I2C.hdma_tx->Init.Priority = DMA_PRIORITY_LOW;
        OLED_I2C.hdma_tx->Init.FIFOMode = DMA_FIFOMODE_DISABLE;

    }
}