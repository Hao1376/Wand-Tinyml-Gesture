/* plat_led.h */
#ifndef __PLAT_LED_H
#define __PLAT_LED_H

#include "bsp_led.h"
#include "plat_os.h"

typedef enum
{
    LED_FAST = 0,
    LED_SLOW,
    LED_ON,
    LED_OFF
} LED_Status;

#define BOARD_LED_MAX 2
extern LED LED_D2;
extern LED LED_D3;

void platform_leds_init(void);       
void LED_Process(LED_Status mode);
uint32_t LED_Tick(void);             

#define LED_ON(led)     (led).on(&(led))
#define LED_OFF(led)    (led).off(&(led))
#define LED_TOGGLE(led) (led).toggle(&(led))
#define LED_BLINK(led, ms) (led).blink(&(led), (ms))

#endif // __PLAT_LED_H
