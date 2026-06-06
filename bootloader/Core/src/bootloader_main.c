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

/**
 * DONE:第一个就是正常流程进入bootloader 也就是我本身就有正确的固件与结构体
 * DONE:第二个就是我是第一次烧录固件与bootloader的情况
 * DONE:第三个就是我现在在ota权重文件的情况
 * DONE:第四个就是我有一个ota结构体损坏或者是解算固件crc32失败的情况--->回退一个版本------>如果仍然失败，还能回退吗，不能回退的话会怎么样
 * DONE:第五个就是我要新OTA固件与结构体的情况
 * 假如ota文件失败了，中间断了，你的流程是什么
 * 假如一直失败，进入1失败了，回退0版本，你会一直循环吗，会自动跳出寻求boot吗
 * 能断点续传吗
 * DONE:如果 Bootloader 等待数据超过一定时间（比如 30秒），自动重启回 App（防止死锁）
 * 是不是要价格固件的签名校验？
 * DONE:我觉得完全可以用哪个没有用的空间，跳入一个区域，这个区域就显示，app加载失败，必须要ota，请重启，然后就死在里面就行了。
 */

#include "ota_app.h"
#include "boot_jump.h"
#include "ota_core.h"
#include "comm.h"

extern void SystemClock_Config(void);
extern void MX_GPIO_Init(void);
extern void MX_USART1_UART_Init(void);
extern void MX_IWDG_Init(void);
extern boot_metadata_t g_current_meta;



int main(void)
{

    // 1. 检查是否被 App 请求进入 OTA
    backup_count=0;//backup次数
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
    MX_USART1_UART_Init(); // 初始化 printf 重定向到 UART
    MX_IWDG_Init();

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
      //BUG:这里有小bug，printf的倒计时是一口气打印出来的
      printf("\rWaiting... %d", i);     // 打印倒计时
      HAL_Delay(1000);              // 等 1 秒
      FEED_WDOG();
      if (g_key_pressed)
      {
        printf("Key detected! Entering OTA.\r\n");
        goto ENTER_OTA;
      }
    }
    printf("Timeout. Booting App...\r\n");

    // 5. 遍历寻找metadata最新日志/第一次烧写赋初值,放入g_current_meta
    Load_Metadata_To_RAM();
ENTER_BACKUP:
    // 6. 验证g_current_meta 完整性
    // BUG:如果使用O2优化，则导致BL跳转地址出现问题，尚未解决，只能使用O0优化
    if (Validate_metadata_crc(&g_current_meta)==BOOT_ERROR) 
    {
      printf("Boot metadata CRC invalid! Entering OTA mode.\r\n");
      goto ENTER_OTA;
    }

    // 7. 尝试启动当前 active slot
    // 设置 ACTIVE_APP_ADDR / ACTIVE_APP_SIZE
    get_active_app_address(&g_current_meta);


    // 8. 验证并尝试启动
    if ((Boot_Jump_ValidateApp(ACTIVE_APP_ADDR)==BOOT_OK)&&(Calculate_App_CRC32(&g_current_meta) == BOOT_OK)) 
    {
      Save_Metadata_To_Flash(); // 更新 log_index 和 struct_crc32
      Boot_Jump_ToApp(ACTIVE_APP_ADDR);
      // 不会返回
    }

    // 9. 当前 slot 无效，尝试切换到另一个 slot
    printf("Active slot invalid. Trying backup slot...\r\n");

    // 10. 切换 active slot 在同一个结构体中切换，这个时候我们认为整个结构体是对两个app的相关配置都是有效的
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
    if ((Boot_Jump_ValidateApp(ACTIVE_APP_ADDR)==BOOT_OK)&&(Calculate_App_CRC32(&g_current_meta) == BOOT_OK)) 
    {
      Save_Metadata_To_Flash();
      Boot_Jump_ToApp(ACTIVE_APP_ADDR);
      // 不会返回
    }
    // 12. 切换存储的ota结构体
    if (Select_struct_for_ota() == BOOT_OK)
    {
        //这里的作用是这样的，就万一数组中的结构体都满足进入这个if的条件(小概率事件)，那他就卡死了，因此要限制次数
        backup_count++;
        if (backup_count <= META_ARRAY_INDEX_MAX)
        {
            printf("Find Backup APP Struct. Try to load for this.\r\n");
            goto ENTER_BACKUP;
        }
        
        // 13. 都无效，进入 OTA 模式
        printf("No valid application found.\r\n");
        JUMP_TO_MINI_SYSTEM();
    }

    printf("All systems have failed. It is necessary to enter the OTA mode.\r\n");

ENTER_OTA:
    printf("Bootloader started. Waiting for OTA commands...\r\n");
    // 14. 初始化传输层和OTA核心
    Transport_Init();
    OTA_Core_Init();
    OTA_Command_t cmd;
    uint32_t last_cmd_tick = HAL_GetTick();
    while (1)
    {
        FEED_WDOG();
        if (Transport_Poll(&cmd)==BOOT_OK)
        {
            last_cmd_tick = HAL_GetTick(); 
            OTA_Core_HandleCommand(&cmd);
        }
        if ((HAL_GetTick() - last_cmd_tick) > OTA_INACTIVITY_MS)
        {
            printf("OTA timeout. No command for 30s. Rebooting...\r\n");
            HAL_Delay(100);
            NVIC_SystemReset();
        }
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