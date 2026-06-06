/**
 * @file task_flash.c
 * @brief W25Q16 SPI Flash + FatFs 
 *
 * 首次上电说明：
 *   需要格式化一次（把 FLASH_NEED_FORMAT 宏定义为 1），
 *   格式化完成后把它改回 0，否则每次上电都会清空文件。
 */

#include "task_defines.h"
#include "plat_spi.h"
#include "w25qxx.h"
#include "w25qxx_diskio.h"
#include "ff.h"
#include "ff_gen_drv.h"

/*首次使用设置为1进行格式化  */

#define FLASH_NEED_FORMAT    1

/* ------------------------------------------------------------------ */
/*  文件系统对象（静态分配，不占任务栈）                               */
/* ------------------------------------------------------------------ */
static FATFS  s_flash_fs;
static char   s_flash_path[4];

/* f_mkfs 需要一个工作缓冲区（4KB），放在函数外静态避免占栈）            */
#if FLASH_NEED_FORMAT
static BYTE   s_work_buf[4096];
#endif


static FRESULT Flash_FatFs_Init(void)
{
    /*底层接口初始化 */
    Flash_SPI_Config();

    /* 2. 注册 diskio 驱动 */
    int drv_num = FATFS_LinkDriver(&W25Qxx_Driver, s_flash_path);
    if (drv_num < 0) {
        LOG_E("FatFs: LinkDriver failed");
        return FR_NOT_READY;
    }
    LOG_I("FatFs: drive registered as %s", s_flash_path);

    /* 3. 首次格式化（仅首次需要） */
#if FLASH_NEED_FORMAT
    LOG_W("FatFs: formatting, please wait a few seconds...");
    FRESULT mkfs_ret = f_mkfs(
        s_flash_path,               /* 驱动器路径，如 "0:" */
        FM_FAT | FM_SFD,            
        0,                          
        s_work_buf,                 
        sizeof(s_work_buf)         
    );
    if (mkfs_ret != FR_OK) {
        LOG_E("FatFs: f_mkfs failed, fr=%d", mkfs_ret);
        return mkfs_ret;
    }
    LOG_I("FatFs: format OK");
#endif

    /* 4. 挂载 */
    FRESULT fr = f_mount(&s_flash_fs, s_flash_path, 1);
    if (fr != FR_OK) {
        LOG_E("FatFs: f_mount failed, fr=%d", fr);
        return fr;
    }
    LOG_I("FatFs: mount OK");
    return FR_OK;
}

/* ------------------------------------------------------------------ */
/*  示例：追加写一行字符串到 /log.txt                                  */
/* ------------------------------------------------------------------ */
static void Flash_WriteLog(const char *msg)
{
    FIL fil;
    uint8_t count=0;
    FRESULT fr = f_open(&fil, "log.txt", FA_OPEN_APPEND | FA_WRITE);
    if (fr != FR_OK) {
        LOG_E("Flash: f_open failed, fr=%d", fr);
        return;
    }

    /* f_puts 不需要 strlen，自动写完返回 */
    if (f_puts(msg, &fil) < 0) {
        LOG_E("Flash: f_puts failed");
    } else {
        LOG_I("Flash: wrote log to log.txt");
    }

    f_close(&fil);
}


void App_FlashTask(void *argument)
{
    (void)argument;

    /* 初始化，失败就挂起自己，不影响其他任务 */
    if (Flash_FatFs_Init() != FR_OK) {
        LOG_E("Flash init failed, task suspended");
        vTaskSuspend(NULL);
    }

    /* 写一条启动日志 */
    Flash_WriteLog("=== Wand boot ===\r\n");

    /*日志轮询、数据缓存 */
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
