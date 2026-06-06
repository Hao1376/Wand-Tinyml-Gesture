/**
 * @file oled_font.h
 * @brief ASCII 8x16 字库头文件
 *
 * 字库包含 ASCII 0x20-0x7F (共96个字符)
 * 每字符16字节，按行存储
 */

#ifndef __OLED_FONT_H__
#define __OLED_FONT_H__

#include <stdint.h>

/* ASCII 8x16 字库 (0x20-0x7F) */
extern const uint8_t OLED_F8X16[][16];

#endif /* __OLED_FONT_H__ */
