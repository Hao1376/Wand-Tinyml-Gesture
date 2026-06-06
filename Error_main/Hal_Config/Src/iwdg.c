#include "iwdg.h"
#include "stm32f4xx_hal.h"
#include "stm32f4xx_hal_iwdg.h"
IWDG_HandleTypeDef hiwdg;


 void MX_IWDG_Init(void) {
  hiwdg.Instance = IWDG;
  hiwdg.Init.Prescaler = IWDG_PRESCALER_256;
  hiwdg.Init.Reload = 0xFFF; // 4095
  // 超时 = (256 * 4095) / 32000 ≈ 32.7 秒
  // 必须大于最大单次 Flash 操作耗时（128KB 扇区擦除约 1~2 秒）
  HAL_IWDG_Init(&hiwdg);
}

void FEED_WDOG(void) { HAL_IWDG_Refresh(&hiwdg); }
