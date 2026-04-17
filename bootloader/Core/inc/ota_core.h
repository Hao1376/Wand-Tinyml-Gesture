#ifndef __OTA_CORE_H
#define __OTA_CORE_H

#ifdef __cplusplus
extern "C"
{
#endif

#include "boot_flash.h"
#include "boot_jump.h"
#include "ota_app.h"
#include "ota_transport.h"


void OTA_Core_Init(void);

    /**
     * @brief 处理一条OTA命令
     *
     * @param cmd 传输层解析好的命令
     *
     * 处理流程:
     *   OTA_CMD_ERASE  → 擦除App Flash → 重置写地址
     *   OTA_CMD_WRITE  → 写64字节 → 地址自动递增
     *   OTA_CMD_VERIFY → 校验向量表 → 跳转App (不返回)
     *
     * 处理完毕后自动通过 Transport_SetStatus() 回传结果
     */
void OTA_Core_HandleCommand(const OTA_Command_t *cmd);

#ifdef __cplusplus
}
#endif

#endif /* __OTA_CORE_H */
