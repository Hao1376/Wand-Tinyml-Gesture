#ifndef _OLED_DRIVER_H
#define _OLED_DRIVER_H

#include <stdint.h>


/* 显存缓冲区 */
extern uint8_t OLED_DisplayBuf[8][128];

/* 初始化 */
extern void OLED_Init(void);

/* 清屏和刷新 */
extern void OLED_Clear(void);
extern void OLED_Update(void);

/* 显示函数 */
extern void OLED_ShowChar(uint8_t x, uint8_t y, char chr);
extern void OLED_ShowString(uint8_t x, uint8_t y, const char *str);
extern void OLED_ShowNum(uint8_t x, uint8_t y, uint32_t num, uint8_t len);
extern void OLED_ShowSignedNum(uint8_t x, uint8_t y, int32_t num, uint8_t len);


/* 便捷宏（自动刷新） */
#define OLED_ShowChar_(x, y, chr)       { OLED_ShowChar(x, y, chr); OLED_Update(); }
#define OLED_ShowString_(x, y, str)      { OLED_ShowString(x, y, str); OLED_Update(); }
#define OLED_ShowNum_(x, y, num, len)    { OLED_ShowNum(x, y, num, len); OLED_Update(); }

#endif
