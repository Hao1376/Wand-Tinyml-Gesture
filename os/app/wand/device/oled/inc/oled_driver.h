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

/* 画图函数 */
extern void OLED_DrawPoint(uint8_t x, uint8_t y, uint8_t bit_val);
extern void OLED_DrawLine(uint8_t x1, uint8_t y1, uint8_t x2, uint8_t y2);
extern void OLED_DrawCircle(uint8_t x, uint8_t y, uint8_t r);

/* 显示函数 */
extern void OLED_ShowChar(uint8_t x, uint8_t y, char chr);
extern void OLED_ShowString(uint8_t x, uint8_t y, const char *str);
extern void OLED_ShowNum(uint8_t x, uint8_t y, uint32_t num, uint8_t len);
extern void OLED_ShowSignedNum(uint8_t x, uint8_t y, int32_t num, uint8_t len);
extern void OLED_ShowFloat(uint8_t x, uint8_t y, float val, uint8_t int_len, uint8_t dec_len);

/* 便捷宏（自动刷新） */
#define OLED_ShowChar_(x, y, chr)       { OLED_ShowChar(x, y, chr); OLED_Update(); }
#define OLED_ShowString_(x, y, str)      { OLED_ShowString(x, y, str); OLED_Update(); }
#define OLED_ShowNum_(x, y, num, len)    { OLED_ShowNum(x, y, num, len); OLED_Update(); }
#define OLED_ShowFloat_(x, y, val, i, d) { OLED_ShowFloat(x, y, val, i, d); OLED_Update(); }

#endif
