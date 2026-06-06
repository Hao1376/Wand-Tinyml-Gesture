/**
 ******************************************************************************
 * @file    transport_uart.c
 * @author  Hao Zhang <hao062234@163.com>
 * @brief   UART 传输层实现文件
 * @version V1.0
 * @date    2026-04-09
 *
 * Detailed description:
 *   - 本文件实现了 UART 传输层功能，包括帧的发送、接收和解析。
 *   - 主要功能包括初始化 UART、接收 OTA 命令、发送 OTA 状态以及处理 DMA 中断。
 ******************************************************************************
 */




#include "comm.h"
#if (OTA_TRANSPORT_SELECT == OTA_TRANSPORT_UART)


#include "transport_uart.h"


volatile static uint8_t rx_complete = 0;
volatile static uint16_t rx_len = 0;
static uint8_t frame_buf[FRAME_MAX_SIZE]; // 解析用DMA缓冲区（副本）




/* ======================== 帧发送 ======================== */

//此函数用来发送OTA状态
static void send_status_frame(uint8_t status)
{
    uint8_t frame[4];
    frame[0] = FRAME_HEAD;
    frame[1] = status;         
    frame[2] = crc8(&status, 1);
    frame[3] = FRAME_TAIL;
    HAL_UART_Transmit(&huart2, frame, sizeof(frame), 100);


}

/*======================== 帧解析 ========================*/
/*  HEAD+CMD+DATA_LEN+DATA+CRC+TAIL(1+1+1+64+1+1)   */
static int parse_frame(const uint8_t *buf, uint16_t len)
{
    /* 检验包头 包尾 和 长度最起码得比最小帧一样*/
    if (len < 5)
        return BOOT_ERROR;
    if (buf[0] != FRAME_HEAD)
      return BOOT_ERROR;
    if (buf[len - 1] != FRAME_TAIL)
        return BOOT_ERROR;

    uint8_t cmd = buf[1];
    uint8_t data_len = buf[2];

    /*算一下长度是不是对的*/
    if ((uint16_t)(5 + data_len) != len)
        return BOOT_ERROR;

    /* 算一下ota来的包CRC8是不是对的 */
    uint8_t expected_crc = crc8(&buf[1], 2 + data_len);
    uint8_t actual_crc = buf[3 + data_len];
    if (expected_crc != actual_crc)
        return BOOT_ERROR;

    /* 提交命令 */
    // todo：这里有点不理解
    if (!cmd_pending && ota_status == OTA_STATUS_READY)
    {
        cmd_code = cmd;
        if (data_len >= 0 && data_len <= OTA_PACKET_SIZE)//防止恶意的长度 导致cpy栈溢出
        {
            memcpy(cmd_data, &buf[3], data_len);//拷贝到缓冲区
        }
        
        /*防止丢包----直接拒绝 */
        if (cmd == OTA_CMD_WRITE && data_len != OTA_PACKET_SIZE)
        {
            return BOOT_ERROR;
        }
        cmd_pending = 1;//命令已经准备好
        ota_status = OTA_STATUS_BUSY;
    }

    return BOOT_OK;
}

/* ======================== 传输层接口实现 ======================== */

// 初始化全局状态，启动OTA接收（DMA/IT）
void Transport_Init(void)
{
    ota_status = OTA_STATUS_READY;
    cmd_pending = 0;
    rx_complete = 0;
    rx_len = 0;

    MX_DMA_Init();
    MX_USART2_UART_Init();

    if (HAL_UARTEx_ReceiveToIdle_DMA(&huart2, rx_buf, FRAME_MAX_SIZE) != HAL_OK) {}
    // 防止发送较大数据发生传输一半就中断了
    __HAL_DMA_DISABLE_IT(&hdma_usart2_rx, DMA_IT_HT);
}

void Transport_DeInit(void)
{
    HAL_UART_DeInit(&huart2);
    HAL_UART_DeInit(&huart1);
}

uint8_t Transport_Poll(OTA_Command_t *cmd)
{
    /* rx_complete从中断回调函数中被赋值 */
    if (rx_complete)
    {
      rx_complete = 0;

      /* 解析帧结构 */
      int ret = parse_frame(frame_buf, rx_len);

      /* 继续接收下一帧 */
      HAL_UARTEx_ReceiveToIdle_DMA(&huart2, rx_buf, FRAME_MAX_SIZE);

      /* 禁用半传输中断 */
      __HAL_DMA_DISABLE_IT(&hdma_usart2_rx, DMA_IT_HT);

      if (ret != BOOT_OK) {return BOOT_ERROR;}//解析失败，丢弃数据
    }

    /* 检测命令是否正确 */
    if (!cmd_pending)
        return BOOT_ERROR;

    /* 保存至命令结构体 */
    cmd->cmd = cmd_code;
    memcpy(cmd->data, cmd_data, OTA_PACKET_SIZE);
    cmd->valid = 1;
    cmd_pending = 0;
    return BOOT_OK;
}
/**
 * @brief 应答帧发送函数
 * 
 * @param status 
 */
void Transport_SetStatus(OTA_Status_t status)
{
    ota_status = status;
    /* UART主动模式: 每次状态变化立即发送应答帧 */
    send_status_frame(status);
}

// 接收“不定长数据”的回调函数（由 HAL_UARTEx_ReceiveToIdle_DMA 触发）
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size) {
  if (huart->Instance == USART2)
  {
    // 防重叠，如果还没处理完，不接收下一帧了
    if (rx_complete) {return; } 
    // 
    if (Size <= FRAME_MAX_SIZE)
    {
      memcpy(frame_buf, rx_buf, Size);
      rx_len = Size;
      rx_complete = 1;
    }
    else 
    {
      rx_len = 0;
      rx_complete = 0;
    }
  }
}






#endif /* OTA_TRANSPORT_UART */
