#include "plat_i2c.h"
#include "bsp_i2c.h"



/**
 * @brief MPU6050 的 I2C 配置（纯轮询，不需要 DMA）
 */
BSP_I2C MPU6050_I2C = {
    .instance    = I2C1,
    .pins = {
        .SDA = {.port = GPIOB, .pin = GPIO_PIN_7, .alternate = GPIO_AF4_I2C1},
        .SCL = {.port = GPIOB, .pin = GPIO_PIN_6, .alternate = GPIO_AF4_I2C1}
    },
    .speed       = Fast_Mode,
    .duty        = BSP_I2C_DUTY_2_1,
    .own_address = 0x10,
    .init        = BSP_I2C_Init,
    .read        = BSP_I2C_Read,
    .write       = BSP_I2C_Write,
    .deinit      = BSP_I2C_DeInit,
    .is_ready    = BSP_I2C_IsReady
};

