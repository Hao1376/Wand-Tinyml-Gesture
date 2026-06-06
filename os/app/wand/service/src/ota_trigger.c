#include "ota_trigger.h"
uint32_t boot_magic_data[1]  __attribute__((section(".boot_magic")));

extern UART_HandleTypeDef huart1;
extern UART_HandleTypeDef huart2;
/* UART接收缓冲 */
uint8_t uart_rx_buf[4];

/**
 * @brief 触发进入Bootloader（不会返回）
 */
void Boot_Trigger_EnterBootloader(void)
{
  boot_magic_data[0] = BOOT_REQUEST_MAGIC;

  __DSB();
  __ISB();

  SCB->VTOR = 0x08000000;
  __DSB();
  __ISB();

  NVIC_SystemReset(); 
}

/**
 * @brief 检查是否收到Boot触发帧
 */
void App_UART_CheckBootTrigger(const uint8_t *data, uint16_t len)
{
    /*帧解析 */
    if (len >= 2)
    {
        if (data[0] == FRAME_HEAD && data[1] == BOOT_TRIGGER_CMD) 
        {
            Boot_Trigger_EnterBootloader();
        }
    }
}

/**
 * @brief 初始化UART触发机制
 *  配置 USART2 接收中断，接收缓冲区为 uart_rx_buf
 *  当接收到数据时，在 HAL_UART_RxCpltCallback() 中调用 App_UART_CheckBootTrigger() 进行帧解析
 *  注意：需要在 HAL_UART_RxCpltCallback() 中再次调用 BSP_UART_Start_IT_Receive() 以保持持续接收
 */
void App_UART_BootTrigger_Init(void)
{
  UART_COM2.start_it_recv(&UART_COM2, uart_rx_buf, 4);
}

