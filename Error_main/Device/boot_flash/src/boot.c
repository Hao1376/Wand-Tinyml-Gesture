#include "boot.h"

/**
 * @brief 直接复位，这里只是封装一下
 * 
 */
void GOTO_Bootloader(void)
{
    HAL_NVIC_SystemReset(); 
}