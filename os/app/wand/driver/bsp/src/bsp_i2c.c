#include "bsp_i2c.h"
#include "stm32f4xx_hal_dma.h"

static void I2C_EnableRCC(I2C_TypeDef *instance)
{
    if (instance == I2C1) __HAL_RCC_I2C1_CLK_ENABLE();
    else if (instance == I2C2) __HAL_RCC_I2C2_CLK_ENABLE();
    else if (instance == I2C3) __HAL_RCC_I2C3_CLK_ENABLE();
}

int BSP_I2C_Init(BSP_I2C *i2c)
{
    /* 第1步：使能时钟 */
    I2C_EnableRCC(i2c->instance);

    /* 第2步：GPIO 配置为 AF_OD */
    BSP_GPIO_Init(&i2c->pins.SDA, BSP_GPIO_MODE_AF_OD);
    BSP_GPIO_Init(&i2c->pins.SCL, BSP_GPIO_MODE_AF_OD);

    /* 第3步：填充句柄 */
    i2c->handle.Instance             = i2c->instance;
    i2c->handle.Init.ClockSpeed      = i2c->speed;
    i2c->handle.Init.DutyCycle       = i2c->duty;          
    i2c->handle.Init.OwnAddress1     = i2c->own_address;
    i2c->handle.Init.AddressingMode  = I2C_ADDRESSINGMODE_7BIT;
    i2c->handle.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    i2c->handle.Init.OwnAddress2     = 0xFF;
    i2c->handle.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    i2c->handle.Init.NoStretchMode   = I2C_NOSTRETCH_DISABLE;

    /* 第4步：HAL I2C 初始化 */
    if (HAL_I2C_Init(&i2c->handle) != HAL_OK) {
        LOG_D("HAL_I2C_Init failed!");
        return EVENT_ERROR;
    }

    /* 第5步：配置DMA */
    if (i2c->hdma_rx) {
        HAL_DMA_Init(i2c->hdma_rx);
        __HAL_LINKDMA(&i2c->handle, hdmarx, *i2c->hdma_rx);
    }
    if (i2c->hdma_tx) {
        HAL_DMA_Init(i2c->hdma_tx);
        __HAL_LINKDMA(&i2c->handle, hdmatx, *i2c->hdma_tx);
    }
    /* 第6步：设置 ACK */
    SET_BIT(i2c->instance->CR1, I2C_CR1_ACK);

    /* 第7步：绑定所有函数指针 */
    i2c->init         = BSP_I2C_Init;
    i2c->read         = BSP_I2C_Read;
    i2c->write        = BSP_I2C_Write;
    i2c->no_reg_read = BSP_I2C_Master_Receive;
    i2c->no_reg_write = BSP_I2C_Master_Transmit;
    i2c->is_ready     = BSP_I2C_IsReady;
    i2c->deinit       = BSP_I2C_DeInit;
    i2c->dma_master_read = BSP_I2C_Receive_DMA;
    i2c->dma_master_write =BSP_I2C_Transmit_DMA;

    return EVENT_OK;
}

// ==================== 轮询模式 ====================

int BSP_I2C_Read(struct BSP_I2C *i2c, uint16_t dev_addr, uint8_t reg_addr,uint8_t *data, uint16_t len)
{
    if (HAL_I2C_Mem_Read(&i2c->handle, dev_addr, reg_addr,I2C_MEMADD_SIZE_8BIT, data, len, HAL_MAX_DELAY) != HAL_OK) {
        return EVENT_ERROR;
    }
    return EVENT_OK;
}

int BSP_I2C_Write(struct BSP_I2C *i2c, uint16_t dev_addr, uint8_t reg_addr,const uint8_t *data, uint16_t len)
{
    if (HAL_I2C_Mem_Write(&i2c->handle, dev_addr, reg_addr,
                          I2C_MEMADD_SIZE_8BIT, (uint8_t *)data, len, HAL_MAX_DELAY) != HAL_OK) {
        return EVENT_ERROR;
    }
    return EVENT_OK;
}

int BSP_I2C_IsReady(struct BSP_I2C *i2c, uint16_t dev_addr, uint32_t trials, uint32_t timeout)
{
    if (HAL_I2C_IsDeviceReady(&i2c->handle, dev_addr, trials, timeout) != HAL_OK) {
        return EVENT_ERROR;
    }
    return EVENT_OK;
}

void BSP_I2C_DeInit(struct BSP_I2C *i2c)
{
    HAL_I2C_DeInit(&i2c->handle);
}


// ==================== DMA 模式====================

int BSP_I2C_Transmit_DMA(struct BSP_I2C *i2c, uint16_t dev_addr,uint8_t *data, uint16_t len)
{
    HAL_StatusTypeDef status = HAL_I2C_Master_Transmit_DMA(
        &i2c->handle,
        dev_addr << 1,
        (uint8_t *)data,
        len
    );
    return (status == HAL_OK) ? EVENT_OK : EVENT_ERROR;
}

int BSP_I2C_Receive_DMA(struct BSP_I2C *i2c, uint16_t dev_addr,uint8_t *data, uint16_t len)
{
    HAL_StatusTypeDef status = HAL_I2C_Master_Receive_DMA(
        &i2c->handle,
        dev_addr << 1,
        data,
        len
    );
    return (status == HAL_OK) ? EVENT_OK : EVENT_ERROR;
}


int BSP_I2C_Master_Transmit(struct BSP_I2C *i2c, uint16_t dev_addr,uint8_t *data, uint16_t len)
{
  HAL_StatusTypeDef status = HAL_I2C_Master_Transmit(&i2c->handle, dev_addr << 1, data, len, HAL_MAX_DELAY);
  return (status == HAL_OK) ? EVENT_OK : EVENT_ERROR;
}

int BSP_I2C_Master_Receive(struct BSP_I2C *i2c, uint16_t dev_addr,uint8_t *data, uint16_t len)
{
  HAL_StatusTypeDef status = HAL_I2C_Master_Receive(&i2c->handle, dev_addr << 1, data, len, HAL_MAX_DELAY);
  return (status == HAL_OK) ? EVENT_OK : EVENT_ERROR;
}
















// ==================== MSP 回调 ====================

void HAL_I2C_MspInit(I2C_HandleTypeDef *hi2c)
{
    /* intentionally empty - clock & GPIO handled by BSP_I2C_Init() */
}

void HAL_I2C_MspDeInit(I2C_HandleTypeDef *hi2c)
{
    /* intentionally empty */
}
