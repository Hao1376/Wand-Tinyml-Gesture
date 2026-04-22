#include "SEGGER_RTT.h"
#include "SEGGER_SYSVIEW.h"
#include "ekf_imu.h"
#include "mpu6050_raw.h"
#include "ota_trigger.h"
#include "plat_key.h"
#include "plat_led.h"
#include "plat_uart.h"
#include "stm32f4xx_hal.h"
#include "stm32f4xx_hal_tim.h" //这里删掉会报错
#include "task_defines.h"
#include "oled_driver.h"
#include "AI_process.h"
void SystemClock_Config(void);
void MX_FREERTOS_Init(void);

int main(void)
{
    DEBUG_EVENT_t debug = EVENT_OK;
    FLASH->ACR = 0x00000000; // 关闭所有预取、缓存
    /*中断向量表 */
    SCB->VTOR = 0x08020000;
    __DSB();
    __ISB();
    /*硬件初始化 */
    HAL_Init();
    SystemClock_Config();
    HAL_MPU_Disable();
    platform_keys_init();
    platform_uart_init();
    platform_leds_init();
    MPU6050_Init();
    /*算法初始化*/
    EKF_Init();
    /*OS与探测器初始化*/
    SEGGER_RTT_Init();
    RTOS_Init();
    SEGGER_SYSVIEW_Conf();
    /*模型初始化*/
    //依据不同任务定制的算子，因此放在任务中进行初始化
    /*bootloader初始化*/
    App_UART_BootTrigger_Init();
    /*启动调度器 */
    //GestureInference_Init();
    vTaskStartScheduler();

    while (1)
    {
      /*不应该运行到这里的哦 Ciallo～(∠・ω< )⌒★*/
    }

}
/* ======================== =====================系统配置 ======================================================================== */
void Error_Handler(void)
{
  __disable_irq();
  while (1) {}
}

void SystemClock_Config(void)
{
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
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}



void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{

  if (htim->Instance == TIM1)
  {
    HAL_IncTick();
  }

}




#ifdef USE_FULL_ASSERT

void assert_failed(uint8_t *file, uint32_t line)
{

}
#endif 