/* bsp_key.h */
#ifndef _BSP_KEY_H
#define _BSP_KEY_H

#include "stm32f4xx_hal.h"
#include <stdbool.h>
#include <stdint.h>

/* ============================================================
 *  KEY IO 描述：端口 + 引脚 + 中断号
 * ============================================================ */
typedef struct KEY_IO {
    GPIO_TypeDef *GPIOX;
    uint16_t      PIN;
    IRQn_Type     IRQn;      
} KEY_IO;

/* ============================================================
 *  按键状态
 * ============================================================ */
typedef enum {
    KEY_STATE_RELEASED = 0,
    KEY_STATE_PRESSED
} KEY_STATE;

/* ============================================================
 *  按键工作模式
 * ============================================================ */
typedef enum {
    KEY_MODE_POLLING = 0,        /* 轮询模式（默认） */
    KEY_MODE_IT_FALLING,         /* 下降沿触发（按下瞬间） */
    KEY_MODE_IT_RISING,          /* 上升沿触发（松开瞬间） */
    KEY_MODE_IT_RISING_FALLING   /* 双边沿触发 */
} KEY_Mode_t;

/* ============================================================
 *  按键事件类型（供 task_key / 上层使用）
 * ============================================================ */
typedef enum {
    KEY_EVENT_NONE = 0,
    KEY_EVENT_SHORT_PRESS,      /* 短按 */
    KEY_EVENT_LONG_PRESS,       /* 长按 */
} KEY_Event_t;

/* ============================================================
 *  KEY 结构体
 * ============================================================ */
typedef struct KEY {
    KEY_IO    pin;             

    KEY_STATE now_state;        //当前状态
    KEY_STATE last_state;      
    KEY_Mode_t mode;           //怎么触发的模式
    uint32_t priority;         //中断的优先级 

    void      (*init)(struct KEY *key);
    void      (*init_it)(struct KEY *key);          
    KEY_STATE (*read)(struct KEY *key);
    bool      (*is_pressed)(struct KEY *key);
    bool      (*is_released)(struct KEY *key);
    void      (*set_NVIC)(struct KEY *key,uint32_t preempt_priority,uint32_t sub_priority);
    void      (*clear_NVIC)(struct KEY *key);
    void      (*update_state)(struct KEY *key);
} KEY, *pKEY;

/* ============================================================
 *  BSP 层 API
 * ============================================================ */
void      BSP_KEY_Init(pKEY key);
void      BSP_KEY_InitIT(pKEY key);                  
KEY_STATE BSP_KEY_Read(pKEY key);
bool      BSP_KEY_IsPressed(pKEY key);
bool      BSP_KEY_IsReleased(pKEY key);
void      BSP_KEY_SetNVIC(pKEY key,
                           uint32_t preempt_priority,
                           uint32_t sub_priority);
void      BSP_KEY_ClearNVIC(pKEY key);
void      BSP_KEY_UpdateState(pKEY key);

#endif // _BSP_KEY_H
