/**
 ******************************************************************************
 * @file    bootloader_main.c
 * @author  Hao Zhang <hao062234@163.com>
 * @version V1.0
 * @date    2026-04-09
 * @brief   Bootloader 主程序入口
 *
 * @details
 *          本文件包含 Bootloader 应用程序的主入口点。
 *          它负责协调系统初始化、启动模式决策逻辑以及双分区固件更新机制。
 *
 * @note    主要特性:
 *          - 硬件抽象层 (HAL) 初始化。
 *          - 启动模式检测 (强制 OTA、按键进入、默认启动)。
 *          - 元数据验证和分区管理 (A/B 回退机制)。
 *          - OTA 传输层和命令处理循环。
 * @debug
 *          首次进行Cmake整合后，进入printf重定向或Hal_delay()函数后，死机！
 *          问题描述 ：死机时 PC 指向 `0x08000590`此处为中断向量表，后续排查发现
 *          PC指向的中断向量表均为stub函数，未被强定义，后续发现是将中断文件作为静态库编入
 *          链接器是将启动文件作为可执行文件编入，因为未从it文件中取用
 ******************************************************************************
 */

#include "ota_app.h"
#include "boot_jump.h"
#include "ota_core.h"
#include "comm.h"

extern void SystemClock_Config(void);
extern void MX_GPIO_Init(void);
extern void MX_USART1_UART_Init(void);
extern boot_metadata_t g_current_meta;



int main(void)
{

    // 1. 检查是否被 App 请求进入 OTA
    uint32_t volatile req = *BOOT_REQUEST_ADDR;
    if (req == BOOT_REQUEST_WEIGHTS_MAGIC) 
    {
      *BOOT_REQUEST_ADDR = 0; // 清除魔数
      // 启动宏开关、然后根据宏开关选择编译某些流程
      force_ota = true;
    }

    // 2. 初始化 HAL 和外设
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    MX_USART1_UART_Init();// 初始化 printf 重定向到 UART

    printf("--- Enter Bootloader ---\r\n");
    Boot_Jump_ToApp(ACTIVE_APP_ADDR);
    // 3. 如果强制 OTA，直接进入
    if (force_ota) 
    {
      printf("Forced into OTA mode by application.\r\n");
      goto ENTER_OTA;
    }

    // 4. 用户选择进入OTA模式 按键中断进入
    printf("If you want to enter OTA mode, Please press the K0 button\r\n");
    printf("Waiting for 5 seconds...\r\n");
    for (int i = 5; i > 0; i--)
    {
      // 这里有小bug，printf的倒计时是一口气打印出来的
      // 不是每秒更新一次，实际测试时是每秒更新一次的，可能是编译优化了，或者是HAL_Delay的实现方式导致的，这个不影响功能，暂时不修复了
      // 另一个bug是进入Hal库函数后，直接HardFault了
      printf("\rWaiting... %d", i); // 打印倒计时
      HAL_Delay(1000);              // 等 1 秒
      if (g_key_pressed)
      {
        printf("Key detected! Entering OTA.\r\n");
        goto ENTER_OTA;
      }
    }
    printf("Timeout. Booting App...\r\n");

    // 5. 遍历寻找metadata最新日志/第一次烧写赋初值,放入g_current_meta
    Load_Metadata_To_RAM();

    // 6. 验证g_current_meta 完整性
    if (Validate_metadata_crc(&g_current_meta)==BOOT_ERROR) 
    {
      printf("Boot metadata CRC invalid! Entering OTA mode.\r\n");
      goto ENTER_OTA;
    }

    // 7. 尝试启动当前 active slot
    // 设置 ACTIVE_APP_ADDR / ACTIVE_APP_SIZE
    get_active_app_address(&g_current_meta);

    // 8. 验证并尝试启动
    if ((Boot_Jump_ValidateApp(ACTIVE_APP_ADDR)==BOOT_OK)&&(Calculate_OTA_App_CRC32() == BOOT_OK)) 
    {
      Save_Metadata_To_Flash(); // 更新 log_index 和 struct_crc32
      Boot_Jump_ToApp(ACTIVE_APP_ADDR);
      // 不会返回
    }

    // 9. 当前 slot 无效，尝试切换到另一个 slot
    printf("Active slot invalid. Trying backup slot...\r\n");

    // 10. 切换 active slot
    if (g_current_meta.active_slot == 0)
    {
      g_current_meta.active_slot = 1; // 切到 B
    }
    else 
    {
      g_current_meta.active_slot = 0; // 切到 A
    }

    // 11. 再次验证并尝试启动
    // 更新 ACTIVE_APP_ADDR / ACTIVE_APP_SIZE
    get_active_app_address(&g_current_meta);

    if ((Boot_Jump_ValidateApp(ACTIVE_APP_ADDR)==BOOT_OK)&&(Calculate_OTA_App_CRC32() == BOOT_OK)) 
    {
      Save_Metadata_To_Flash();
      Boot_Jump_ToApp(ACTIVE_APP_ADDR);
      // 不会返回
    }

    // 12. 都无效，进入 OTA 模式
    printf("No valid application found. Entering OTA mode.\r\n");

ENTER_OTA:
    printf("Bootloader started. Waiting for OTA commands...\r\n");
    // 13. 初始化传输层和OTA核心
    Transport_Init();
    OTA_Core_Init();
    OTA_Command_t cmd;
    while (1)
    {
      if (Transport_Poll(&cmd))
      {
        OTA_Core_HandleCommand(&cmd);
      }
      // 可选：喂看门狗
    }
}


/* ======================== 系统配置 ================================= */
/**
 * @brief System Clock Configuration
 * @retval None
 */
void SystemClock_Config(void) {
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 168;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;

  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
    while (1) {
    }
  }

  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                                RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK) {
    while (1) {
    }
  }
}

void MX_GPIO_Init(void) {
   GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /*Configure GPIO pin : PE4 (按键) */
  GPIO_InitStruct.Pin = GPIO_PIN_4;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI4_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI4_IRQn);
  
  /*Configure GPIO pin : PA5 (LED 测试引脚) */
  GPIO_InitStruct.Pin = GPIO_PIN_5;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if(GPIO_Pin == GPIO_PIN_4)
  {
    g_key_pressed = true;
  }
}
/* ======================== Main ======================== */