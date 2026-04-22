/* services/inc/logger.h */
#ifndef LOGGER_H
#define LOGGER_H

#include <stdarg.h>
#include <stdint.h>
#include "plat_uart.h"
#include "comm_config.h"
typedef enum {
  LOG_LEVEL_ERROR = 0,
  LOG_LEVEL_WARN,
  LOG_LEVEL_INFO,
  LOG_LEVEL_DEBUG
} LogLevel_t;

void Logger_Init(void);
void Log_Output(LogLevel_t level, const char *fmt, ...);

#if defined(DEBUG_PRINT)
// 全部开启
#define LOG_AI(fmt, ...)                                                      \
    Log_Output(LOG_LEVEL_INFO, fmt, ##__VA_ARGS__)
#define LOG_E(fmt, ...)                                                        \
  Log_Output(LOG_LEVEL_ERROR, "[E] " fmt "\r\n", ##__VA_ARGS__)
#define LOG_W(fmt, ...)                                                        \
  Log_Output(LOG_LEVEL_WARN, "[W] " fmt "\r\n", ##__VA_ARGS__)
#define LOG_I(fmt, ...)                                                        \
  Log_Output(LOG_LEVEL_INFO, "[I] " fmt "\r\n", ##__VA_ARGS__)
#define LOG_D(fmt, ...)                                                        \
  Log_Output(LOG_LEVEL_DEBUG, "[D][%s:%d] " fmt "\r\n", __FILE__, __LINE__,    \
             ##__VA_ARGS__)
#elif defined(ERROR_DEBUG)
// 只有 D 开启，其他关闭
#define LOG_AI(fmt, ...)                                                      \
    Log_Empty(LOG_LEVEL_INFO, fmt, ##__VA_ARGS__)
#define LOG_E(fmt, ...)                                                        \
    Log_Empty(LOG_LEVEL_ERROR, "[E] " fmt "\r\n", ##__VA_ARGS__)
#define LOG_W(fmt, ...)                                                        \
    Log_Empty(LOG_LEVEL_WARN, "[W] " fmt "\r\n", ##__VA_ARGS__)
#define LOG_I(fmt, ...)                                                        \
    Log_Empty(LOG_LEVEL_INFO, "[I] " fmt "\r\n", ##__VA_ARGS__)
#define LOG_D(fmt, ...)                                                        \
    Log_Output(LOG_LEVEL_DEBUG, "[D][%s:%d] " fmt "\r\n", __FILE__, __LINE__,    \
             ##__VA_ARGS__)
#else
// 全部关闭
#define LOG_AI(fmt, ...)                                                      \
    Log_Empty(LOG_LEVEL_INFO, fmt, ##__VA_ARGS__)
#define LOG_E(fmt, ...)                                                        \
    Log_Empty(LOG_LEVEL_ERROR, "[E] " fmt "\r\n", ##__VA_ARGS__)
#define LOG_W(fmt, ...)                                                        \
    Log_Empty(LOG_LEVEL_WARN, "[W] " fmt "\r\n", ##__VA_ARGS__)
#define LOG_I(fmt, ...)                                                        \
    Log_Empty(LOG_LEVEL_INFO, "[I] " fmt "\r\n", ##__VA_ARGS__)
#define LOG_D(fmt, ...)                                                        \
    Log_Empty(LOG_LEVEL_DEBUG, "[D][%s:%d] " fmt "\r\n", __FILE__, __LINE__,     \
            ##__VA_ARGS__)
#endif
#define LOG_COLLECT(fmt, ...)                                                   \
    Log_Output(LOG_LEVEL_DEBUG,fmt "\r\n",##__VA_ARGS__)
#endif
