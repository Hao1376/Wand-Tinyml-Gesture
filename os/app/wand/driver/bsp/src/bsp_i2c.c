#include "bsp_i2c.h"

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
    i2c->handle.Init.DutyCycle       = i2c->duty;          // ✅ 改动：用结构体配置值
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



    /* 第6步：设置 ACK */
    SET_BIT(i2c->instance->CR1, I2C_CR1_ACK);

    /* 第7步：绑定所有函数指针 */
    i2c->init         = BSP_I2C_Init;
    i2c->read         = BSP_I2C_Read;
    i2c->write        = BSP_I2C_Write;
    i2c->is_ready     = BSP_I2C_IsReady;
    i2c->deinit       = BSP_I2C_DeInit;


    return EVENT_OK;
}

// ==================== 轮询模式 ====================

int BSP_I2C_Read(struct BSP_I2C *i2c, uint8_t dev_addr, uint8_t reg_addr,
                 uint8_t *data, uint16_t len)
{
    if (HAL_I2C_Mem_Read(&i2c->handle, dev_addr, reg_addr,
                         I2C_MEMADD_SIZE_8BIT, data, len, HAL_MAX_DELAY) != HAL_OK) {
        return EVENT_ERROR;
    }
    return EVENT_OK;
}

int BSP_I2C_Write(struct BSP_I2C *i2c, uint8_t dev_addr, uint8_t reg_addr,
                  const uint8_t *data, uint16_t len)
{
    if (HAL_I2C_Mem_Write(&i2c->handle, dev_addr, reg_addr,
                          I2C_MEMADD_SIZE_8BIT, (uint8_t *)data, len, HAL_MAX_DELAY) != HAL_OK) {
        return EVENT_ERROR;
    }
    return EVENT_OK;
}

int BSP_I2C_IsReady(struct BSP_I2C *i2c, uint8_t dev_addr, uint32_t trials, uint32_t timeout)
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

// ==================== DMA 模式（带寄存器地址）====================

int BSP_I2C_DMA_Write(struct BSP_I2C *i2c, uint8_t dev_addr, uint8_t reg_addr,
                      const uint8_t *data, uint16_t len)
{
    // 先写寄存器地址，再 DMA 发送数据
    // 注意：HAL 没有 Mem_Write_DMA，需要分两步或手动拼包
    // 这里用 Master_Transmit_DMA，调用者需自行拼接 [reg_addr, data]
    HAL_StatusTypeDef status = HAL_I2C_Master_Transmit_DMA(
        &i2c->handle,
        dev_addr << 1,
        (uint8_t *)data,
        len
    );
    return (status == HAL_OK) ? EVENT_OK : EVENT_ERROR;
}

int BSP_I2C_DMA_Read(struct BSP_I2C *i2c, uint8_t dev_addr, uint8_t reg_addr,
                     uint8_t *data, uint16_t len)
{
    HAL_StatusTypeDef status = HAL_I2C_Master_Receive_DMA(
        &i2c->handle,
        dev_addr << 1,
        data,
        len
    );
    return (status == HAL_OK) ? EVENT_OK : EVENT_ERROR;
}

// ==================== DMA 模式（原始传输，无寄存器地址）====================

int BSP_I2C_Transmit_DMA(struct BSP_I2C *i2c, uint8_t dev_addr,
                         const uint8_t *data, uint16_t len)
{
    HAL_StatusTypeDef status = HAL_I2C_Master_Transmit_DMA(
        &i2c->handle,
        dev_addr << 1,
        (uint8_t *)data,
        len
    );
    return (status == HAL_OK) ? EVENT_OK : EVENT_ERROR;
}

int BSP_I2C_Receive_DMA(struct BSP_I2C *i2c, uint8_t dev_addr,
                        uint8_t *data, uint16_t len)
{
    HAL_StatusTypeDef status = HAL_I2C_Master_Receive_DMA(
        &i2c->handle,
        dev_addr << 1,
        data,
        len
    );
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
