/* plat_key.h */
#ifndef _PLAT_KEY_H
#define _PLAT_KEY_H

#include "bsp_key.h"

/* ============================================================
 *  板级常量定义
 * ============================================================ */
#define BOARD_KEY_MAX 2  /* 板上按键数量 */
#define KEY_CHAOSHI 1500 /* 长按阈值 (ms) */

/* ============================================================
 *  按键实例（定义在 plat_key.c，这里声明）
 * ============================================================ */
extern KEY KEY_D0;
extern KEY KEY_D1;

/* ============================================================
 *  平台层 API
 * ============================================================ */

/**
 * @brief 统一初始化所有按键
 */
void platform_keys_init(void);

/* ============================================================
 *  快捷宏
 * ============================================================ */
#define KEY_INIT(key) (key).init(&(key))
#define KEY_INIT_IT(key) (key).init_it(&(key))

#define KEY_READ(key) (key).read(&(key))
#define KEY_IS_PRESSED(key) (key).is_pressed(&(key))
#define KEY_IS_RELEASED(key) (key).is_released(&(key))

#define KEY_SET_NVIC(key, p, s) (key).set_NVIC(&(key), (p), (s))
#define KEY_CLEAR_NVIC(key) (key).clear_NVIC(&(key))

#define KEY_UPDATE_STATE(key) (key).update_state(&(key))

#endif // _PLAT_KEY_H
