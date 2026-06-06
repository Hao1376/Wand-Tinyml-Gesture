#include "oled_driver.h"
#include "oled_font.h"
#include "plat_i2c.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

/* 字库引用（定义在oled_font.c） */
extern const uint8_t OLED_F8X16[][16];

/* OLED I2C地址: 0x3C (7位地址，HAL_I2C函数会自动左移1位变成0x78) */
#define OLED_I2C_ADDR     0x3C

/* 控制字节 */
#define OLED_CMD          0x00    /* 命令模式 */
#define OLED_DATA         0x40    /* 数据模式 */

/* 显存缓冲区 */
uint8_t OLED_DisplayBuf[8][128];

/* OLED坐标结构体 */
typedef struct {
    uint8_t x;
    uint8_t y;
} OLED_Pos;

/*===============================================================*/
/* 内部函数                                                        */
/*===============================================================*/
/**
 * @brief DMA配置
 * 
 */
static void OLED_DAM_CONFIG(void)
{
  OLED_I2C.hdma_tx->Instance = DMA1_Stream6;
  OLED_I2C.hdma_tx->Init.Channel = DMA_CHANNEL_5;
  OLED_I2C.hdma_tx->Init.Direction = DMA_MEMORY_TO_PERIPH;
  OLED_I2C.hdma_tx->Init.PeriphInc = DMA_PINC_DISABLE;
  OLED_I2C.hdma_tx->Init.MemInc = DMA_MINC_ENABLE;
  OLED_I2C.hdma_tx->Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
  OLED_I2C.hdma_tx->Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
  OLED_I2C.hdma_tx->Init.Mode = DMA_NORMAL;
  OLED_I2C.hdma_tx->Init.Priority = DMA_PRIORITY_LOW;
  OLED_I2C.hdma_tx->Init.FIFOMode = DMA_FIFOMODE_DISABLE;
}
/**
 * @brief I2C初始化（由OLED_Init调用）
 */
static void OLED_I2C_Init(void)
{

  /* 第1步：先初始化I2C（会配置DMA并Link） */
    OLED_DAM_CONFIG();
    OLED_I2C.init(&OLED_I2C);
}

/**
 * @brief 发送命令到OLED（轮询模式，初始化用）
 */
static void OLED_SendCommand(uint8_t cmd)
{
    extern BSP_I2C OLED_I2C;
    uint8_t buf[2] = {OLED_CMD, cmd};
    /* 使用轮询模式，避免DMA等待问题 */
    OLED_I2C.no_reg_write(&OLED_I2C, OLED_I2C_ADDR, buf, 2);
}

/**
 * @brief 发送数据到OLED（轮询模式）
 */
static void OLED_SendData(uint8_t *data, uint16_t len)
{
    extern BSP_I2C OLED_I2C;
    uint8_t *buf = (uint8_t *)malloc(len + 1);
    if (buf == NULL) return;
    buf[0] = OLED_DATA;
    memcpy(&buf[1], data, len);
    /* 使用轮询模式，简单可靠 */
    OLED_I2C.no_reg_write(&OLED_I2C, OLED_I2C_ADDR , buf, len + 1);
    free(buf);
}

/**
 * @brief 画点
 */
void OLED_DrawPoint(uint8_t x, uint8_t y, uint8_t bit_val)
{
    if (x >= 128 || y >= 64) return;
    uint8_t page = y / 8;
    uint8_t bit = y % 8;
    if (bit_val) {
        OLED_DisplayBuf[page][x] |= (1 << bit);
    } else {
        OLED_DisplayBuf[page][x] &= ~(1 << bit);
    }
}

/**
 * @brief 画线（Bresenham算法）
 */
void OLED_DrawLine(uint8_t x1, uint8_t y1, uint8_t x2, uint8_t y2)
{
    int16_t dx = abs(x2 - x1);
    int16_t dy = abs(y2 - y1);
    int16_t sx = (x1 < x2) ? 1 : -1;
    int16_t sy = (y1 < y2) ? 1 : -1;
    int16_t err = dx - dy;

    while (1) {
        OLED_DrawPoint(x1, y1, 1);
        if (x1 == x2 && y1 == y2) break;
        int16_t e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x1 += sx; }
        if (e2 < dx)  { err += dx; y1 += sy; }
    }
}

/**
 * @brief 画圆（Bresenham算法）
 */
void OLED_DrawCircle(uint8_t x, uint8_t y, uint8_t r)
{
    int16_t x0 = 0, y0 = r;
    int16_t d = 3 - 2 * r;

    while (x0 <= y0) {
        OLED_DrawPoint(x + x0, y + y0, 1);
        OLED_DrawPoint(x - x0, y + y0, 1);
        OLED_DrawPoint(x + x0, y - y0, 1);
        OLED_DrawPoint(x - x0, y - y0, 1);
        OLED_DrawPoint(x + y0, y + x0, 1);
        OLED_DrawPoint(x - y0, y + x0, 1);
        OLED_DrawPoint(x + y0, y - x0, 1);
        OLED_DrawPoint(x - y0, y - x0, 1);
        if (d < 0) {
            d = d + 4 * x0 + 6;
        } else {
            d = d + 4 * (x0 - y0) + 10;
            y0--;
        }
        x0++;
    }
}

/*===============================================================*/
/* 字符显示函数                                                    */
/*===============================================================*/

/**
 * @brief 显示单个字符（8x16点阵）
 * @param x 列坐标 0-127
 * @param y 行坐标 0-48（必须是8的倍数：0, 8, 16, 32, 48）
 *
 * @note 字库按列存储：前8字节=第1-8列，后8字节=第9-16列
 *       每字节 = 该列8个像素（bit0=最上行，bit7=最下行）
 */
void OLED_ShowChar(uint8_t x, uint8_t y, char chr)
{
    uint8_t i;

    if (x >= 128 || y >= 64) return;

    /* 获取字符索引（ASCII 0x20-0x7E） */
    uint8_t index = (uint8_t)chr - ' ';
    if (index > 95) return;

    /* 计算起始页 */
    uint8_t page_start = y / 8;
    if (page_start >= 8) return;

    /* 逐列处理（8列） */
    for (i = 0; i < 8; i++) {
        if (x + i >= 128) break;

        /* 字库按列存储：每字节直接对应一列8个像素 */
        OLED_DisplayBuf[page_start][x + i] = OLED_F8X16[index][i];       /* 上半8行 */
        if (page_start + 1 < 8) {
            OLED_DisplayBuf[page_start + 1][x + i] = OLED_F8X16[index][i + 8]; /* 下半8行 */
        }
    }
}

/**
 * @brief 显示字符串
 */
void OLED_ShowString(uint8_t x, uint8_t y, const char *str)
{
    uint8_t origin_x = x;

    while (*str) {
        /* 换行符处理 */
        if (*str == '\n') {
            x = origin_x;
            y += 16;
            str++;
            continue;
        }
        /* 超出屏幕宽度自动换行 */
        if (x > 128 - 8) {
            x = origin_x;
            y += 16;
        }
        /* 超出屏幕高度则停止 */
        if (y > 64 - 16) break;

        OLED_ShowChar(x, y, *str);
        x += 8;
        str++;
    }
}

/**
 * @brief 显示无符号整数
 */
void OLED_ShowNum(uint8_t x, uint8_t y, uint32_t num, uint8_t len)
{
    char buf[12];
    uint8_t i;

    if (len > 10) len = 10;

    for (i = 0; i < len; i++) {
        buf[len - 1 - i] = '0' + (num % 10);
        num /= 10;
        if (num == 0) break;
    }
    for (; i < len - 1; i++) {
        buf[len - 2 - i] = '0';
    }
    buf[len] = '\0';

    OLED_ShowString(x, y, buf);
}

/**
 * @brief 显示有符号整数
 */
void OLED_ShowSignedNum(uint8_t x, uint8_t y, int32_t num, uint8_t len)
{
    if (num < 0) {
        OLED_ShowChar(x, y, '-');
        x += 8;
        num = -num;
        len--;
    }
    OLED_ShowNum(x, y, (uint32_t)num, len);
}

/**
 * @brief 显示浮点数
 */
void OLED_ShowFloat(uint8_t x, uint8_t y, float val, uint8_t int_len, uint8_t dec_len)
{
    char buf[32];

    if (val < 0) {
        OLED_ShowChar(x, y, '-');
        x += 8;
        val = -val;
    }

    snprintf(buf, sizeof(buf), "%*.*f", int_len + dec_len + 1, dec_len, val);
    OLED_ShowString(x, y, buf);
}

/*===============================================================*/
/* 核心驱动函数                                                   */
/*===============================================================*/

/**
 * @brief 清屏
 */
void OLED_Clear(void)
{
    memset(OLED_DisplayBuf, 0, sizeof(OLED_DisplayBuf));
}

/**
 * @brief 刷新显存到屏幕
 */
void OLED_Update(void)
{
    uint8_t i, j;

    for (i = 0; i < 8; i++) {
        /* 设置页地址和列地址 */
        OLED_SendCommand(0xB0 + i);    /* 页地址 */
        OLED_SendCommand(0x00);         /* 列低4位 */
        OLED_SendCommand(0x10);         /* 列高4位 */

        /* 发送128字节数据 */
        OLED_SendData(OLED_DisplayBuf[i], 128);
    }
}

/**
 * @brief OLED初始化
 */
void OLED_Init(void)
{
    /* 初始化I2C */
    OLED_I2C_Init();

    /* SSD1306初始化序列 */
    OLED_SendCommand(0xAE);  /* 关闭显示 */

    OLED_SendCommand(0xD5);   /* 设置时钟 */
    OLED_SendCommand(0x80);

    OLED_SendCommand(0xA8);   /* 设置多路复用 */
    OLED_SendCommand(0x3F);

    OLED_SendCommand(0xD3);   /* 设置显示偏移 */
    OLED_SendCommand(0x00);

    OLED_SendCommand(0x40);   /* 设置显示开始行 */

    OLED_SendCommand(0xA1);   /* 段重映射（左右反置）*/
    OLED_SendCommand(0xC8);   /* COM扫描方向（上下反置）*/

    OLED_SendCommand(0xDA);   /* COM引脚配置 */
    OLED_SendCommand(0x12);

    OLED_SendCommand(0x81);   /* 对比度设置 */
    OLED_SendCommand(0xCF);

    OLED_SendCommand(0xD9);   /* 预充电 */
    OLED_SendCommand(0xF1);

    OLED_SendCommand(0xDB);   /* VCOMH */
    OLED_SendCommand(0x30);

    OLED_SendCommand(0xA4);   /* 整个显示开启/关闭 */
    OLED_SendCommand(0xA6);   /* 正常/反色显示 */

    OLED_SendCommand(0x8D);   /* 充电泵 */
    OLED_SendCommand(0x14);

    OLED_SendCommand(0xAF);   /* 开启显示 */

    /* 清屏并刷新 */
    OLED_Clear();
    OLED_Update();
}
