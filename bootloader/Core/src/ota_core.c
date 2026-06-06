/**
 ******************************************************************************
 * @file    ota_core.c
 * @author  Hao Zhang <hao062234@163.com>
 * @brief   OTA 核心功能实现文件
 * @version V1.0
 * @date    2026-04-09
 *
 * Detailed description:
 *   - 本文件实现了 OTA 核心功能，包括 OTA 命令处理、状态管理以及与 Flash 操作的接口。
 *   - 主要功能包括处理 OTA 结构体写入、擦除、写入和校验命令，并根据命令结果更新状态。
 *   - 这些功能是 Bootloader OTA 流程的核心部分，确保了 OTA 更新的正确性和可靠性。
 ******************************************************************************
 */

#include "ota_core.h"
#include "ota_app.h"
static bool ota_write_started =false;
uint32_t ota_weights_addr=WEIGHTS_START_ADDR;

/**
 * @brief 初始化OTA核心 
 */
void OTA_Core_Init(void)
{
    if (force_ota)
    {
        /*只有OTA Weights时才会从这里定义地址 */
        ACTIVE_APP_ADDR = ota_weights_addr;
        Transport_SetStatus(OTA_STATUS_READY);//给上位机发送(就绪态)状态
    }
    else
    {
        /* OTA App */
        Transport_SetStatus(OTA_STATUS_READY);//给上位机发送(就绪态)状态
    }
}
/* ------------------------------- 具体业务逻辑实现 ------------------------------------ */


/**
 * @brief 处理 OTA 结构体写入命令
 */
static void OTA_HandleStructWrite(const OTA_Command_t *cmd)
{
    if (!force_ota)
    {
        /*检查一下写入的结构体*/
        /*这里仅作初次校验与保存*/
        if (Save_New_Metadata(cmd) == 0)
        {
            Transport_SetStatus(OTA_STATUS_READY);
        }
        else
        {
            Transport_SetStatus(OTA_STATUS_ERROR);
        }
    }
    else
    {
        Transport_SetStatus(OTA_STATUS_ERROR);// 权重文件升级模式不接受结构体写入命令，直接报错 上位机也不应该发这样的指令
    }
}


/**
 * @brief 处理 OTA 擦除命令
 */
static void OTA_HandleErase(void)
{

    if (Boot_Flash_EraseApp() == BOOT_OK)
    {
        ota_write_started = false;
        Transport_SetStatus(OTA_STATUS_READY);
            
    }
    else
    {
        Transport_SetStatus(OTA_STATUS_ERROR);
    }
   
}


/**
 * @brief 处理 OTA 写入命令
 */
static void OTA_HandleWrite(const OTA_Command_t *cmd)
{
    //APP仅在首包设置起始地址，如果是权重文件，在CORE_Init中已经设置好了
    if (!ota_write_started) {
        if (force_ota == 0) {
            get_active_app_address(&g_newOTA_meta);
        }
        ota_write_started = true;
    }

    if (Boot_Flash_Write(ACTIVE_APP_ADDR, cmd->data, OTA_PACKET_SIZE) == 0)
    {
        ACTIVE_APP_ADDR += OTA_PACKET_SIZE;
        Transport_SetStatus(OTA_STATUS_READY);
    }
    else
    {
        Transport_SetStatus(OTA_STATUS_ERROR);
    }
}


/**
 * @brief 处理 OTA 校验命令
 */
static void OTA_HandleVerify(void)
{
    bool is_valid = 0;
    bool Write_New_Sturct=0;
    if(force_ota==0)
    {
        // 验证写入app的有效性，一方面是固件CRC32校验，一方面是向量表校验，只有都通过才算成功
        get_active_app_address(&g_newOTA_meta);
        is_valid = (bool)(Boot_Jump_ValidateApp(ACTIVE_APP_ADDR) && (Calculate_App_CRC32(&g_newOTA_meta) == 1));
        Write_New_Sturct=true;
    }
    else
    {
        //ota权重文件之后
        //加载结构体，并在其中找到启动哪个app，在此处会将ACTIVE_APP_ADDR从权重问价你地址改成app地址
        Load_Metadata_To_RAM();
        get_active_app_address(&g_current_meta);
        is_valid = (bool)(Boot_Jump_ValidateApp(ACTIVE_APP_ADDR) && (Calculate_App_CRC32(&g_current_meta) == 1));
        Write_New_Sturct=false;
        
    }
    if (is_valid)
    {
        // 2. 成功流程：发送状态 -> 延时 -> 保存 -> 跳转
        Transport_SetStatus(OTA_STATUS_DONE);

        // 3. 把新的 metadata 保存到 Flash，放在flash的数组中,这里是ota app的流程 保存结构体
        if(Write_New_Sturct==true)
        {
            g_current_meta = g_newOTA_meta;
            Save_Metadata_To_Flash();
        }
        // 4.释放外设 跳转至APP
        Transport_DeInit();
        Boot_Jump_ToApp(ACTIVE_APP_ADDR);
        
        /* 永不返回 */
        while(1); 
    }
    else
    {
        Transport_SetStatus(OTA_STATUS_ERROR);
    }
}




/**
 * @brief  OTA 命令处理主入口
 * *流程：app升级---->写入结构体，擦除app，写入app，验证app
 * *     权重升级----->擦除+写入+验证
 */
void OTA_Core_HandleCommand(const OTA_Command_t *cmd)
{
    // 1. 统一入口：先置为 BUSY，防止重入
    Transport_SetStatus(OTA_STATUS_BUSY);

    // 2. 分发命令
    switch (cmd->cmd)
    {
        case OTA_CMD_STRUCT_WRITE:
            OTA_HandleStructWrite(cmd);
            break;

        case OTA_CMD_ERASE:
            OTA_HandleErase();
            break;

        case OTA_CMD_WRITE:
            OTA_HandleWrite(cmd);
            break;

        case OTA_CMD_VERIFY:
            OTA_HandleVerify();
            break;

        default:
            Transport_SetStatus(OTA_STATUS_ERROR);
            break;
    }
}
