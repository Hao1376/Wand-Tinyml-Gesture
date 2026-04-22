/* services/src/logger.c */
#include "logger.h"

#include "FreeRTOS.h"
#include "semphr.h"
#include <stdarg.h>
#include <stdio.h>


static SemaphoreHandle_t s_mutexUart = NULL;
static LogLevel_t s_currentLevel = LOG_LEVEL_DEBUG;

void Logger_Init(void)
{ s_mutexUart = xSemaphoreCreateMutex(); }

void Log_Output(LogLevel_t level, const char *fmt, ...) 
{
    if (level > s_currentLevel)
        return;

    va_list args;
    va_start(args, fmt);

    if (s_mutexUart != NULL && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
    {
        if (xSemaphoreTake(s_mutexUart, portMAX_DELAY) == pdTRUE)
        {
            vprintf(fmt, args);
            xSemaphoreGive(s_mutexUart);
        }
    }
    else
    {
        /* 调度器未启动时直接输出 */
        vprintf(fmt, args);
    }
    va_end(args);
}
int __io_putchar(int ch) {
  /* 通过 huart1 阻塞发送一个字节 */
  // UART_COM1.send(&UART_COM1, (uint8_t *)&ch, 1);
  
  UART_COM2.send(&UART_COM2, (uint8_t *)&ch, 1);
  return ch;
}

void Log_Empty(LogLevel_t level, const char *fmt, ...) {
    /* 占位函数，什么都不做 */
    (void)level;
    (void)fmt;
}