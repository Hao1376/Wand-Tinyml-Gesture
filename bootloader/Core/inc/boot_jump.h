#ifndef __BOOT_JUMP_H
#define __BOOT_JUMP_H

#ifdef __cplusplus
extern "C"
{
#endif
#include "comm.h"
#include "ota_app.h"

/**
 * @brief 验证App固件有效性
 * @param app_address App起始地址（向量表）
 * @return 1=有效, 0=无效
 *
 * 验证内容：
 * - 栈指针在RAM范围内（0x20000000 - 0x20002000）
 * - 栈指针4字节对齐
 * - 复位向量在App Flash范围内
 * - 复位向量是Thumb指令（LSB=1）
 */
int32_t Boot_Jump_ValidateApp(uint32_t app_address);

/**
 * @brief XIP跳转到App（不返回）
 * @param app_address App起始地址
 *
 * 流程：
 * 1. 关闭中断
 * 2. 清除NVIC（M0+只有1组ISER/ICER）
 * 3. 反初始化外设（I2C, GPIO, SysTick）
 * 4. 复位时钟到HSI
 * 5. 设置VTOR = app_address
 * 6. 汇编跳转：MSR MSP + BX Reset_Handler
 */
void Boot_Jump_ToApp(uint32_t app_address);
void JUMP_TO_MINI_SYSTEM(void);
#ifdef __cplusplus
}
#endif

#endif /* __BOOT_JUMP_H */
