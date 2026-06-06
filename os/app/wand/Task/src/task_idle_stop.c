

#include "SEGGER_SYSVIEW.h"
#include "mpu6050_raw.h"
#include "plat_key.h"
#include "plat_led.h"
#include "stm32f4xx_hal.h"
#include "task_defines.h"
#include <stdbool.h>


extern void SystemClock_Config(void);
#define LOW_POWER_TIMEOUT_MS (15 * 1000) // 15秒无操作进入低功耗
extern volatile uint32_t last_time;

static void LowPower_PrepareGPIO(void) {

  GPIO_InitTypeDef gpio_init;
  gpio_init.Mode = GPIO_MODE_ANALOG;
  gpio_init.Pull = GPIO_NOPULL;
  gpio_init.Speed = GPIO_SPEED_FREQ_LOW;

  /* PA13=SWDIO, PA14=SWCLK, PA15=JTDI */
  gpio_init.Pin = GPIO_PIN_All & ~(GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15);
  HAL_GPIO_Init(GPIOA, &gpio_init);

  /* PB3=TDO/SWO, PB4=nTRST */
  gpio_init.Pin = GPIO_PIN_All & ~(GPIO_PIN_3 | GPIO_PIN_4);
  HAL_GPIO_Init(GPIOB, &gpio_init);

  gpio_init.Pin = GPIO_PIN_All;
  HAL_GPIO_Init(GPIOC, &gpio_init);
  HAL_GPIO_Init(GPIOD, &gpio_init);

  /* PE4 = KEY_D1 (唤醒源)*/
  gpio_init.Pin = GPIO_PIN_All & ~GPIO_PIN_4;
  HAL_GPIO_Init(GPIOE, &gpio_init);

  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_RCC_SYSCFG_CLK_ENABLE();

  RCC->AHB1ENR |= RCC_AHB1ENR_CCMDATARAMEN;
  RCC->AHB1LPENR |= RCC_AHB1LPENR_SRAM1LPEN | RCC_AHB1LPENR_SRAM2LPEN |
                    RCC_AHB1LPENR_GPIOELPEN;

  RCC->AHB2LPENR = 0;
  RCC->AHB3LPENR = 0;
  RCC->APB1LPENR = RCC_APB1LPENR_PWRLPEN;
  RCC->APB2LPENR = RCC_APB2LPENR_SYSCFGLPEN;
}

void Reset_Task(void) {
  platform_keys_init();
  platform_uart_init();
  platform_leds_init();
  MPU6050_Init();
  OLED_Init();
}

void vApplicationIdleHook(void) {
  uint32_t now = HAL_GetTick();
  uint32_t idle_time = now - last_time;

  if (idle_time < LOW_POWER_TIMEOUT_MS)
    {
    //__WFI();// Sleep：CPU 停，SysTick 1ms 自动唤醒，零延迟恢复
    // vPortSuppressTicksAndSleep里面做了
    return ;

  } else
    {
    // ===== 进 STOP 前 =====

    // 停 SysTick 计数器 + 清挂起（PENDSTSET 会导致 WFI 立刻返回）
    SysTick->CTRL &= ~SysTick_CTRL_ENABLE_Msk;
    SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk;

    LowPower_PrepareGPIO();

    // EXTI 只保留 KEY_D1 (PE4) 唤醒，禁用 EXTI3 防虚假唤醒
    EXTI->IMR &= ~(1 << 3);
    EXTI->PR = 0x007FFFFF;
    __HAL_PWR_CLEAR_FLAG(PWR_FLAG_WU);


    uint32_t nvic_save[2];
    nvic_save[0] = NVIC->ISER[0];
    nvic_save[1] = NVIC->ISER[1];
    NVIC->ICER[0] = 0xFFFFFFFF;
    NVIC->ICER[1] = 0xFFFFFFFF;
    NVIC->ICER[2] = 0xFFFFFFFF;
    NVIC->ISER[0] = (1 << 10); // EXTI4 only
    NVIC->ICPR[0] = 0xFFFFFFFF;
    NVIC->ICPR[1] = 0xFFFFFFFF;
    NVIC->ICPR[2] = 0xFFFFFFFF;

    HAL_PWR_EnterSTOPMode(PWR_LOWPOWERREGULATOR_ON, PWR_STOPENTRY_WFI);

    // ===== 唤醒后 =====

    SysTick->CTRL |= SysTick_CTRL_ENABLE_Msk; // 恢复 SysTick
    NVIC->ISER[0] = nvic_save[0];             // 恢复 NVIC
    NVIC->ISER[1] = nvic_save[1];
    EXTI->IMR |= (1 << 3); // 恢复 EXTI3

    SystemClock_Config(); // 恢复 PLL，内部会重新 HAL_InitTick → 启动 TIM1
    Reset_Task();
    SEGGER_SYSVIEW_Conf(); // 重新初始化 SystemView，让 J-Link 重连
    last_time = HAL_GetTick();
  }
}

