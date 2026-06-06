#ifndef _BSP_I2C_
#define _BSP_I2C_
#include "bsp_gpio.h"
#include "stm32f4xx_hal.h"
#include "stm32f4xx_hal_i2c.h"
#include "comm_config.h"
#include "logger.h"

typedef enum BSP_I2C_Speed_t {
    Stander_Mode = 100000,
    Fast_Mode    = 400000
} BSP_I2C_Speed_t;

typedef enum BSP_I2C_Duty_t {
    BSP_I2C_DUTY_2_1  = 0,
    BSP_I2C_DUTY_16_9 = 1
} BSP_I2C_Duty_t;

typedef struct I2C_PORT {
    struct BSP_GPIO SDA;
    struct BSP_GPIO SCL;
} I2C_PROT;

typedef struct BSP_I2C {
    I2C_HandleTypeDef handle;
    I2C_TypeDef      *instance;
    I2C_PROT           pins;
    BSP_I2C_Speed_t   speed;
    BSP_I2C_Duty_t    duty;
    uint32_t          own_address;

    // ===== DMA 支持 =====
    DMA_HandleTypeDef *hdma_tx; // 指向 TX DMA 句柄
    DMA_HandleTypeDef *hdma_rx; // 指向 RX DMA 句柄

    // ===== 基础接口（带寄存器地址，轮询模式）=====
    int  (*init)(struct BSP_I2C *i2c);
    int  (*read)(struct BSP_I2C *i2c, uint16_t dev_addr, uint8_t reg_addr, uint8_t *data, uint16_t len);
    int  (*write)(struct BSP_I2C *i2c, uint16_t dev_addr, uint8_t reg_addr, const uint8_t *data, uint16_t len);
    int  (*no_reg_write)(struct BSP_I2C *i2c, uint16_t dev_addr,uint8_t *data, uint16_t len);
    int  (*no_reg_read)(struct BSP_I2C *i2c, uint16_t dev_addr,uint8_t *data, uint16_t len);
    int  (*is_ready)(struct BSP_I2C *i2c, uint16_t dev_addr, uint32_t trials, uint32_t timeout);
    void (*deinit)(struct BSP_I2C *i2c);

    int (*dma_master_write)(struct BSP_I2C *i2c, uint16_t dev_addr,uint8_t *data, uint16_t len);
    int (*dma_master_read)(struct BSP_I2C *i2c,uint16_t dev_addr,uint8_t *data, uint16_t len);

} BSP_I2C;

// ===== 函数声明 =====
//当调用这个函数的时候，不要移位设备地址！！！
int  BSP_I2C_Init(BSP_I2C *i2c);
int  BSP_I2C_Read(struct BSP_I2C *i2c, uint16_t dev_addr, uint8_t reg_addr, uint8_t *data, uint16_t len);
int  BSP_I2C_Write(struct BSP_I2C *i2c, uint16_t dev_addr, uint8_t reg_addr, const uint8_t *data, uint16_t len);
int  BSP_I2C_IsReady(struct BSP_I2C *i2c, uint16_t dev_addr, uint32_t trials, uint32_t timeout);
void BSP_I2C_DeInit(struct BSP_I2C *i2c);
int  BSP_I2C_Transmit_DMA(struct BSP_I2C *i2c, uint16_t dev_addr,uint8_t *data, uint16_t len);
int  BSP_I2C_Receive_DMA(struct BSP_I2C *i2c, uint16_t dev_addr,uint8_t *data, uint16_t len);
int BSP_I2C_Master_Transmit(struct BSP_I2C *i2c, uint16_t dev_addr,uint8_t *data, uint16_t len);
int BSP_I2C_Master_Receive(struct BSP_I2C *i2c, uint16_t dev_addr,uint8_t *data, uint16_t len);
#endif
