/* plat_i2c_software.h */
#ifndef __PLAT_I2C_SOFTWARE_H
#define __PLAT_I2C_SOFTWARE_H

#include "bsp_gpio.h"
#include <stdint.h>


extern BSP_GPIO i2c_scl;
extern BSP_GPIO i2c_sda;

#define I2C_Set_SDA(mode)  BSP_GPIO_Write(&i2c_sda, (BSP_GPIO_State_t)(mode))
#define I2C_Set_SCL(mode)  BSP_GPIO_Write(&i2c_scl, (BSP_GPIO_State_t)(mode))
#define I2C_Read_SDA()     BSP_GPIO_Read(&i2c_sda)
#define I2C_Read_SCL()     BSP_GPIO_Read(&i2c_scl)

void I2C_Delay_us(uint32_t us);
void I2C_Start(void);
void I2C_Stop(void);
void I2C_Send_Ack(void);
void I2C_Send_NAck(void);
uint8_t I2C_Wait_Ack(void);
uint8_t I2C_Write_Byte(uint8_t data);
uint8_t I2C_Read_Byte(uint8_t ack);
uint8_t I2C_Write_Buffer(uint8_t dev_addr, uint8_t reg_addr, uint16_t len, uint8_t *data);
uint8_t I2C_Read_Buffer(uint8_t dev_addr, uint8_t reg_addr, uint16_t len, uint8_t *data);

#endif
