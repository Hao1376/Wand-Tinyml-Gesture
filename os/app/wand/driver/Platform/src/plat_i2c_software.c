/**
 * @file plat_i2c_software.c
 * @author Hao Zhang (hao062234@163.com)
 * @brief 此处为 I2C 软件模拟的实现，使用 GPIO 模拟 I2C 时序，主要调用BSP_GPIO的相关接口，提供给上层调用
 * @version 0.1
 * @date 2026-04-17
 * 
 * @copyright Copyright (c) 2026
 * 
 */

#include "plat_i2c_software.h"


BSP_GPIO i2c_scl = {.port = GPIOB,
                    .pin = GPIO_PIN_6,
                    .direction = BSP_GPIO_DIR_OUTPUT,
                    .mode = BSP_GPIO_MODE_OUTPUT_OD};

BSP_GPIO i2c_sda = {.port = GPIOB,
                    .pin = GPIO_PIN_7,
                    .direction = BSP_GPIO_DIR_OUTPUT,
                    .mode = BSP_GPIO_MODE_OUTPUT_OD};
/**
 * @brief 微秒级延时
 * @note 系数需根据主频调整。STM32F1 (72MHz) 下，系数 10-12 较准。
 *       如果通信不稳定，请尝试增大此系数以降低速度。
 */
void I2C_Delay_us(uint32_t us)
{
    uint32_t i;
    // 循环次数 = us * 系数
    // 这里的 __NOP() 确保编译器不会优化掉循环，并提供稳定的时间基准
    for(i = 0; i < us * 12; i++)
    {
        __NOP(); 
    }
}

// 短延时宏，提高代码可读性 (对应 ~2us)
#define I2C_Delay() I2C_Delay_us(2)

/**
 * @brief 产生 I2C 起始信号
 * 时序：SCL 高电平时，SDA 由 高->低
 */
void I2C_Start(void)
{
    __disable_irq();

    I2C_Set_SDA(BSP_GPIO_HIGH);
    I2C_Set_SCL(BSP_GPIO_HIGH);
    I2C_Delay();

    I2C_Set_SDA(BSP_GPIO_LOW); // SDA 拉低
    I2C_Delay();

    I2C_Set_SCL(BSP_GPIO_LOW); // SCL 拉低，锁定总线
    I2C_Delay();
}

/**
 * @brief 产生 I2C 停止信号
 * 时序：SCL 高电平时，SDA 由 低->高
 */
void I2C_Stop(void)
{
    I2C_Set_SDA(BSP_GPIO_LOW);
    I2C_Set_SCL(BSP_GPIO_LOW);
    I2C_Delay();

    I2C_Set_SCL(BSP_GPIO_HIGH);   // SCL 拉高
    I2C_Delay();

    I2C_Set_SDA(BSP_GPIO_HIGH);   // SDA 拉高
    I2C_Delay();

    // 恢复全局中断
    __enable_irq();
}

/**
 * @brief 主机发送应答 (ACK)
 * 时序：SCL 低期间拉低 SDA，然后拉高 SCL
 */
void I2C_Send_Ack(void)
{
    I2C_Set_SDA(BSP_GPIO_LOW);
    I2C_Delay();
    
    I2C_Set_SCL(BSP_GPIO_HIGH);
    I2C_Delay();
    
    I2C_Set_SCL(BSP_GPIO_LOW);
    I2C_Delay();
    
    // 释放 SDA (为后续操作做准备)
    I2C_Set_SDA(BSP_GPIO_HIGH); 
    I2C_Delay();
}

/**
 * @brief 主机发送非应答 (NACK)
 * 时序：SCL 低期间拉高 SDA，然后拉高 SCL
 */
void I2C_Send_NAck(void)
{
  I2C_Set_SDA(BSP_GPIO_HIGH);
  I2C_Delay();

  I2C_Set_SCL(BSP_GPIO_HIGH);
  I2C_Delay();

  I2C_Set_SCL(BSP_GPIO_LOW);
  I2C_Delay();

  I2C_Set_SDA(BSP_GPIO_HIGH);
  I2C_Delay();
}

/**
 * @brief 等待从机应答
 * @return 0: 收到 ACK; 1: 收到 NACK (或超时错误)
 */
uint8_t I2C_Wait_Ack(void)
{
    uint8_t retry = 0;
    
    I2C_Set_SDA(BSP_GPIO_HIGH); // 释放 SDA，让从机控制
    I2C_Delay();
    
    I2C_Set_SCL(BSP_GPIO_HIGH); // 拉高 SCL，准备读取应答
    I2C_Delay();
    
    // 检测 SDA 是否为低 (ACK)
    while (I2C_Read_SDA())
    {
        retry++;
        if (retry > 250) // 简单的超时机制
        {
            I2C_Set_SCL(BSP_GPIO_LOW);
            I2C_Stop(); // 出错则强制停止
            return 1;   // 返回错误
        }
        I2C_Delay_us(1); // 短暂延时防止死锁
    }
    
    I2C_Set_SCL(BSP_GPIO_LOW); // 拉低 SCL
    I2C_Delay();
    
    return 0; // 成功收到 ACK
}

/**
 * @brief 发送 1 位数据
 */
void I2C_Send_Bit(uint8_t bit)
{
    if (bit)
        I2C_Set_SDA(BSP_GPIO_HIGH);
    else
        I2C_Set_SDA(BSP_GPIO_LOW);
    
    I2C_Delay();
    
    I2C_Set_SCL(BSP_GPIO_HIGH);
    I2C_Delay();
    
    I2C_Set_SCL(BSP_GPIO_LOW);
    I2C_Delay();
}

/**
 * @brief 读取 1 位数据
 * @return 0 或 1
 */
uint8_t I2C_Read_Bit(void)
{
    uint8_t bit;
    
    I2C_Set_SDA(BSP_GPIO_HIGH); // 释放 SDA
    I2C_Delay();
    
    I2C_Set_SCL(BSP_GPIO_HIGH);
    I2C_Delay();
    
    bit = I2C_Read_SDA();
    
    I2C_Set_SCL(BSP_GPIO_LOW);
    I2C_Delay();
    
    return bit;
}

/**
 * @brief 发送一个字节
 * @param data: 要发送的数据
 * @return 0: 成功 (收到 ACK); 1: 失败 (收到 NACK)
 */
uint8_t I2C_Write_Byte(uint8_t data)
{
    for (int i = 0; i < 8; i++)
    {
        // 从最高位 (MSB) 开始发送
        I2C_Send_Bit((data >> (7 - i)) & 0x01);
    }
    
    return I2C_Wait_Ack();
}

/**
 * @brief 读取一个字节
 * @param ack: 0 -> 发送 ACK (继续读下一个); 1 -> 发送 NACK (结束读取)
 * @return 读取到的数据
 */
uint8_t I2C_Read_Byte(uint8_t ack)
{
    uint8_t data = 0;
    
    for (int i = 0; i < 8; i++)
    {
        data <<= 1;
        if (I2C_Read_Bit())
            data |= 0x01;
    }
    
    if (ack)
        I2C_Send_NAck();
    else
        I2C_Send_Ack();
        
    return data;
}

/* --- 便捷封装函数 (直接调用这些即可操作传感器) --- */

/**
 * @brief 向设备写入缓冲区 (支持多字节)
 * @param dev_addr: 设备地址 (如 0x68)
 * @param reg_addr: 寄存器地址
 * @param data: 数据指针
 * @param len: 数据长度
 * @return 0: 成功; 1: 失败
 */
uint8_t I2C_Write_Buffer(uint8_t dev_addr, uint8_t reg_addr, uint16_t len, uint8_t *data)
{
    I2C_Start();
    
    // 1. 发送设备写地址 (Addr << 1 | 0)
    if (I2C_Write_Byte(dev_addr << 1)) {
        I2C_Stop();
        return 1;
    }
    
    // 2. 发送寄存器地址
    if (I2C_Write_Byte(reg_addr)) {
        I2C_Stop();
        return 1;
    }
    
    // 3. 循环发送数据
    for (uint16_t i = 0; i < len; i++)
    {
        if (I2C_Write_Byte(data[i])) {
            I2C_Stop();
            return 1;
        }
    }
    
    I2C_Stop();
    return 0;
}

/**
 * @brief 从设备读取缓冲区 (支持多字节)
 * @param dev_addr: 设备地址
 * @param reg_addr: 寄存器地址
 * @param len: 读取长度 (参数位置已调整到 data 之前)
 * @param data: 接收缓冲指针
 * @return 0: 成功; 1: 失败
 */
uint8_t I2C_Read_Buffer(uint8_t dev_addr, uint8_t reg_addr, uint16_t len, uint8_t *data)
{
    I2C_Start();
    
    // 1. 发送写命令以设置寄存器指针
    if (I2C_Write_Byte(dev_addr << 1)) {
        I2C_Stop();
        return 1;
    }
    
    if (I2C_Write_Byte(reg_addr)) {
        I2C_Stop();
        return 1;
    }
    
    // 2. 重新发起起始信号 (Repeated Start)
    I2C_Start();
    
    // 3. 发送读命令 (Addr << 1 | 1)
    if (I2C_Write_Byte((dev_addr << 1) | 1)) {
        I2C_Stop();
        return 1;
    }
    
    // 4. 循环读取数据
    for (uint16_t i = 0; i < len; i++)
    {
        // 最后一个字节发送 NACK (1)，其他发送 ACK (0)
        uint8_t ack_flag = (i == (len - 1)) ? 1 : 0;
        data[i] = I2C_Read_Byte(ack_flag);
    }
    
    I2C_Stop();
    return 0;
}