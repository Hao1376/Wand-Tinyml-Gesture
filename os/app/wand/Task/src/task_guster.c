#include "AI_process.h"
#include "bsp_key.h"
#include "ekf_imu.h"
#include "oled_driver.h"
#include "plat_led.h"
#include "task_defines.h"


/* 滑动窗口缓冲区 */
static GestureFrame s_window[GESTURE_WINDOW_SIZE];
static uint16_t s_frame_count = 0;

/* 状态标志：防止在采集过程中重复触发 */
static bool s_is_collecting = false;

extern inline void Guster(GestureResult result);

/* ------------------------------------------------------------------ */
/*  手势识别任务 (最终完善版)                                           */
/* ------------------------------------------------------------------ */
void GestureTask(void *pvParameters) {
  (void)pvParameters;

  /* 1. 初始化推理引擎 */
  if (GestureInference_Init() != 0) {
    vTaskDelete(NULL);
    LOG_I("Gesture inference initialization failed");
    return;
  }

  KEY_Event_t key_event;
  LED_Status led_mode;
  GestureResult result;

  for (;;) {
    /* 非采集时永久等待按键信号，让 Idle 任务能跑满 15s 进 STOP；
     * 采集期间不依赖此信号，靠 vTaskDelay(10ms) 控制节奏 */
    if (xQueueReceive(xQueue_Key, &key_event, s_is_collecting ? pdMS_TO_TICKS(10) : portMAX_DELAY) == pdTRUE) {
      
      // 只响应短按，且当前没有在采集数据（防止重复触发）
      if (key_event == KEY_EVENT_SHORT_PRESS ) {
        
        // --- 准备阶段 ---
        s_is_collecting = true; // 标记开始采集
        s_frame_count = 0;      // 确保从头开始
        OLED_Clear();
        // 设置 LED，不用每次循环都发队列
        led_mode = LED_FAST; 
        xQueueSend(xQueue_Led, &led_mode, 0);
      }
    }

    // --- 核心逻辑：状态机 ---
    
    // 如果按键触发了采集，或者正在采集中
    if (s_is_collecting) {
      
      if (s_frame_count < GESTURE_WINDOW_SIZE) {
        // --- 阶段 A: 数据采集 ---
        
        // 1. EKF 解算
        EKF_PROCESS();

        // 2. 填充数据
        EKF_PROCESS_TO_OUTESIDE_DATA(
            &s_window[s_frame_count].qw, &s_window[s_frame_count].qx,
            &s_window[s_frame_count].qy, &s_window[s_frame_count].qz,
            &s_window[s_frame_count].ax, &s_window[s_frame_count].ay,
            &s_window[s_frame_count].az);

        // 3. 计数器自增
        s_frame_count++;

        // 4. 延时 10ms (让出 CPU)
        vTaskDelay(pdMS_TO_TICKS(10));
      } 
      else {
        // --- 阶段 B: 推理 ---
        
        // 【优化】推理时灯常亮
        led_mode = LED_ON;
        xQueueSend(xQueue_Led, &led_mode, 0);

        if (GestureInference_Run(s_window, &result) == 0) {
          LOG_I("[Gesture] Result: %-12s  conf=%.2f",
                GestureInference_LabelName(result.label), result.confidence);
          Guster(result);
        }

        // --- 阶段 C: 收尾 ---
        
        // 恢复 LED (比如关掉或变慢闪)
        led_mode = LED_OFF; // 或者 LED_SLOW
        xQueueSend(xQueue_Led, &led_mode, 0);

        // 重置状态
        s_frame_count = 0;
        s_is_collecting = false; // 允许下一次按键触发
      }
    }
  }
}

// 保持内联
inline void Guster(GestureResult result) {
  switch (result.label) {
  case GESTURE_CIRCLE:
    LOG_I("Circle detected");
    OLED_ShowString_(0, 0, "Circle");
    break;
  case GESTURE_NO_MOTION:
    LOG_I("No motion detected");
    OLED_ShowString_(0, 0, "No motion");
    break;
  case GESTURE_SQA:
    LOG_I("SQA detected");
    OLED_ShowString_(0, 0, "SQA");
    break;
  default:
    break;
  }
}