/**
 ******************************************************************************
 * @file    boot_jump.c
 * @author  Hao Zhang <hao062234@163.com>
 * @brief   Bootloader 跳转功能实现文件
 * @version V1.0
 * @date    2026-04-09
 *
 * Detailed description:
 *   - 本文件实现了 Bootloader 的跳转功能，包括从 Bootloader 跳转到应用程序的流程。
 *   - 主要功能包括关闭外设、复位 GPIO、关闭中断、停止 SysTick、设置 VTOR 指向应用程序以及安全跳转。
 ******************************************************************************
 */

#include "boot_jump.h"
#include "comm.h"


extern boot_metadata_t g_current_meta;
/*
* Boot_Jump_ToApp流程：
1.关闭外设
2.重初始化GPIO
3.关闭中断
4.停止SysTick
5.复位时钟到HSI
6.从向量表读取SP和Reset_Handler
7.设置VTOR指向App
8.汇编安全跳转
*/
void Boot_Jump_ToApp(uint32_t app_address)
{

    /* 1. 关闭外设
      __HAL_RCC_I2C1_FORCE_RESET();
      __HAL_RCC_I2C1_RELEASE_RESET();*/

    /* 2. 复位GPIO 高阻态模式 */
    GPIO_InitTypeDef gpio_analog = {0};
    gpio_analog.Mode = GPIO_MODE_ANALOG;
    gpio_analog.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &gpio_analog);
    HAL_GPIO_Init(GPIOB, &gpio_analog);
    HAL_GPIO_Init(GPIOC, &gpio_analog);
    HAL_GPIO_Init(GPIOD, &gpio_analog);
    HAL_GPIO_Init(GPIOH, &gpio_analog);
    HAL_GPIO_Init(GPIOE, &gpio_analog);

    // 3. 关闭中断
    /* 禁用所有中断（共 8 个寄存器，每个 32 位 → 最多 256 个中断） */
    __disable_irq();
    for (int i = 0; i < 8; i++)
    {
        NVIC->ICER[i] = 0xFFFFFFFFU;
    }

    /* 清除所有挂起中断 */
    for (int i = 0; i < 8; i++)
    {
        NVIC->ICPR[i] = 0xFFFFFFFFU;
    }

    // 4. 停止SysTick
    SysTick->CTRL = 0; // 1. 关闭计数器和中断
    SysTick->LOAD = 0; // 2. 清重载值（非必须，但干净）
    SysTick->VAL = 0;  // 3. 清当前值（防止残留中断）

    /*5. f4不重配时钟，简单版 如果需要低功耗bootloader 就需要重配时钟 这里暂不做重配 */

    /* 6. 从向量表读取SP和Reset_Handler */
    uint32_t stack_pointer = *(volatile uint32_t *)app_address;
    uint32_t reset_handler = *(volatile uint32_t *)(app_address + 4);

    /* 7. 设置VTOR指向App */
    SCB->VTOR = app_address; // VTOR重定位中断向量表
    __DSB();                 // 数据同步屏障，确保所有内存访问完成
    __ISB();                 // 清空处理器流水线，强制后续指令从新配置的向量表取指。 修改完VTOR后必须执行，否则可能会执行错误的指令。
    /* 8. 汇编安全跳转 */
    __asm volatile(
        "MSR MSP, %0\n" /* 设置主堆栈指针 */
        "BX %1\n" /* 跳转到Reset_Handler */
        :
        : "r"(stack_pointer), "r"(reset_handler)
        : "memory");
    while (1)
    {
    }
}

/**
 * @brief 验证App固件有效性
 */
int32_t Boot_Jump_ValidateApp(uint32_t app_address)
{
    /* 获取栈指针（向量表偏移0） */
    uint32_t stack_pointer = *(volatile uint32_t *)app_address;

    /* 获取复位向量（向量表偏移4） */
    uint32_t reset_vector = *(volatile uint32_t *)(app_address + 4);

    /* 1. 验证栈指针在RAM范围内,因为要执行app 肯定是从我定义的app开始呀 */
    if (stack_pointer < SRAM_START || stack_pointer > (SRAM_START + SRAM_SIZE))
    {
        return BOOT_ERROR;
    }

    /* 2. 验证栈指针4字节对齐 */
    if ((stack_pointer & 0x03) != 0)
    {
        return BOOT_ERROR;
    }

    /* 3. 验证复位向量在App Flash范围内 */
    if (reset_vector < ACTIVE_APP_ADDR || reset_vector >= (ACTIVE_APP_ADDR + ACTIVE_APP_SIZE)) {
      return BOOT_ERROR;
    }

    /* 4. 验证复位向量是Thumb指令（最低位为1） */
    if ((reset_vector & 0x01) == 0)
    {
        return BOOT_ERROR;
    }
    return BOOT_OK;
}

void JUMP_TO_MINI_SYSTEM(void)
{
    ACTIVE_APP_ADDR=ERROR_MAIN_START_ADDR;
    ACTIVE_APP_SIZE=ERROR_MAIN_SIZE;
    if (Boot_Jump_ValidateApp(ERROR_MAIN_START_ADDR) == BOOT_OK)
    {
        printf("Do not have correct struct, Enter minimum functional system \r\n");
        Boot_Jump_ToApp(ERROR_MAIN_START_ADDR);
    }
    printf("ERROR Enter minimum functional system\r\n");
    
}