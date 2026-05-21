/**
 ******************************************************************************
 * @file    uart_dma.c
 * @brief   USART1 + DMA1_CH4  串口数据上传模块
 *
 * 数据帧格式 (定长 32 字节, 小端):
 *  Byte  0    : 帧头 0xAA
 *  Byte  1    : 帧头 0x55
 *  Byte  2    : 帧类型 0x01 = 实时数据帧
 *  Byte  3    : 序号 (0~255 循环)
 *  Byte  4- 5 : wind_speed  × 100  uint16  (单位 cm/s → 显示 m/s)
 *  Byte  6- 7 : teng_voltage × 100 uint16  (单位 10mV → 显示 V)
 *  Byte  8- 9 : teng_current × 10  uint16  (单位 0.1mA → 显示 mA)
 *  Byte 10-11 : teng_power   × 10  uint16  (单位 0.1mW → 显示 mW)
 *  Byte 12-13 : emg_voltage  × 100 uint16
 *  Byte 14-15 : emg_current  × 10  uint16
 *  Byte 16-17 : emg_power    × 10  uint16
 *  Byte 18-19 : total_power  × 10  uint16
 *  Byte 20    : work_mode  (0=TENG 1=SYNC 2=EMG)
 *  Byte 21-24 : teng_energy_uwh uint32 (单位 μWh)
 *  Byte 25-28 : emg_energy_uwh  uint32 (单位 μWh)
 *  Byte 29-30 : 保留 0x00
 *  Byte 31    : CRC8 (Byte0~Byte30 的 CRC8/MAXIM)
 *
 * 引脚: PA9=TX  PA10=RX  (USART1)
 * 波特率: 115200
 ******************************************************************************
 */

#include "uart_dma.h"
#include "stm32f10x.h"
#include <string.h>

#define FRAME_LEN   32
#define FRAME_HEAD0 0xAA
#define FRAME_HEAD1 0x55
#define FRAME_TYPE  0x01

static uint8_t  tx_buf[FRAME_LEN];
static volatile uint8_t tx_busy = 0;
static uint8_t  seq = 0;

/* ============================================================
 * CRC8/MAXIM (多项式 0x31, 初始值 0x00)
 * ============================================================ */
static uint8_t CRC8_Calc(const uint8_t *data, uint8_t len)
{
    uint8_t crc = 0x00;
    uint8_t i, j;
    for (i = 0; i < len; i++)
    {
        crc ^= data[i];
        for (j = 0; j < 8; j++)
            crc = (crc & 0x80) ? ((crc << 1) ^ 0x31) : (crc << 1);
    }
    return crc;
}

/* ============================================================
 * USART1 + DMA1_CH4 初始化
 * ============================================================ */
void UART_DMA_Init(void)
{
    USART_InitTypeDef  USART_InitStruct;
    DMA_InitTypeDef    DMA_InitStruct;
    GPIO_InitTypeDef   GPIO_InitStruct;
    NVIC_InitTypeDef   NVIC_InitStruct;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1 |
                           RCC_APB2Periph_GPIOA, ENABLE);
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_DMA1, ENABLE);

    /* PA9 TX: 复用推挽 */
    GPIO_InitStruct.GPIO_Pin   = GPIO_Pin_9;
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* PA10 RX: 浮空输入 */
    GPIO_InitStruct.GPIO_Pin   = GPIO_Pin_10;
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* USART1 配置 */
    USART_InitStruct.USART_BaudRate            = 115200;
    USART_InitStruct.USART_WordLength          = USART_WordLength_8b;
    USART_InitStruct.USART_StopBits            = USART_StopBits_1;
    USART_InitStruct.USART_Parity              = USART_Parity_No;
    USART_InitStruct.USART_Mode                = USART_Mode_Tx | USART_Mode_Rx;
    USART_InitStruct.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_Init(USART1, &USART_InitStruct);
    USART_DMACmd(USART1, USART_DMAReq_Tx, ENABLE);
    USART_Cmd(USART1, ENABLE);

    /* DMA1 CH4 (USART1_TX) */
    DMA_DeInit(DMA1_Channel4);
    DMA_InitStruct.DMA_PeripheralBaseAddr = (uint32_t)&USART1->DR;
    DMA_InitStruct.DMA_MemoryBaseAddr     = (uint32_t)tx_buf;
    DMA_InitStruct.DMA_DIR                = DMA_DIR_PeripheralDST;
    DMA_InitStruct.DMA_BufferSize         = FRAME_LEN;
    DMA_InitStruct.DMA_PeripheralInc      = DMA_PeripheralInc_Disable;
    DMA_InitStruct.DMA_MemoryInc          = DMA_MemoryInc_Enable;
    DMA_InitStruct.DMA_PeripheralDataSize = DMA_PeripheralDataSize_Byte;
    DMA_InitStruct.DMA_MemoryDataSize     = DMA_MemoryDataSize_Byte;
    DMA_InitStruct.DMA_Mode               = DMA_Mode_Normal;   /* 单次传输 */
    DMA_InitStruct.DMA_Priority           = DMA_Priority_Medium;
    DMA_InitStruct.DMA_M2M                = DMA_M2M_Disable;
    DMA_Init(DMA1_Channel4, &DMA_InitStruct);

    /* DMA 传输完成中断 */
    DMA_ITConfig(DMA1_Channel4, DMA_IT_TC, ENABLE);
    NVIC_InitStruct.NVIC_IRQChannel                   = DMA1_Channel4_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStruct.NVIC_IRQChannelSubPriority        = 0;
    NVIC_InitStruct.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStruct);
}

/* ============================================================
 * DMA 传输完成中断 -> 清除忙标志
 * ============================================================ */
void DMA1_Channel4_IRQHandler(void)
{
    if (DMA_GetITStatus(DMA1_IT_TC4))
    {
        DMA_ClearITPendingBit(DMA1_IT_TC4);
        tx_busy = 0;
    }
}

/* ============================================================
 * 打包并发送一帧实时数据
 * 参数单位与 main.c 中 SystemData_t 一致 (float)
 * ============================================================ */
void UART_SendFrame(float wind, float teng_v, float teng_i, float teng_p,
                    float emg_v,  float emg_i,  float emg_p,
                    float total_p, uint8_t mode,
                    float teng_e_mwh, float emg_e_mwh)
{
    if (tx_busy) return;   /* 上帧未发完, 丢弃本帧 */

    tx_buf[0]  = FRAME_HEAD0;
    tx_buf[1]  = FRAME_HEAD1;
    tx_buf[2]  = FRAME_TYPE;
    tx_buf[3]  = seq++;

    uint16_t w  = (uint16_t)(wind    * 100.0f);
    uint16_t tv = (uint16_t)(teng_v  * 100.0f);
    uint16_t ti = (uint16_t)(teng_i  * 10.0f);
    uint16_t tp = (uint16_t)(teng_p  * 10.0f);
    uint16_t ev = (uint16_t)(emg_v   * 100.0f);
    uint16_t ei = (uint16_t)(emg_i   * 10.0f);
    uint16_t ep = (uint16_t)(emg_p   * 10.0f);
    uint16_t tt = (uint16_t)(total_p * 10.0f);
    uint32_t te = (uint32_t)(teng_e_mwh * 1000.0f);  /* mWh -> μWh */
    uint32_t ee = (uint32_t)(emg_e_mwh  * 1000.0f);

    /* 小端存储 */
    tx_buf[4]  = (uint8_t)(w  & 0xFF);  tx_buf[5]  = (uint8_t)(w  >> 8);
    tx_buf[6]  = (uint8_t)(tv & 0xFF);  tx_buf[7]  = (uint8_t)(tv >> 8);
    tx_buf[8]  = (uint8_t)(ti & 0xFF);  tx_buf[9]  = (uint8_t)(ti >> 8);
    tx_buf[10] = (uint8_t)(tp & 0xFF);  tx_buf[11] = (uint8_t)(tp >> 8);
    tx_buf[12] = (uint8_t)(ev & 0xFF);  tx_buf[13] = (uint8_t)(ev >> 8);
    tx_buf[14] = (uint8_t)(ei & 0xFF);  tx_buf[15] = (uint8_t)(ei >> 8);
    tx_buf[16] = (uint8_t)(ep & 0xFF);  tx_buf[17] = (uint8_t)(ep >> 8);
    tx_buf[18] = (uint8_t)(tt & 0xFF);  tx_buf[19] = (uint8_t)(tt >> 8);
    tx_buf[20] = mode;
    tx_buf[21] = (uint8_t)(te & 0xFF);
    tx_buf[22] = (uint8_t)((te >> 8)  & 0xFF);
    tx_buf[23] = (uint8_t)((te >> 16) & 0xFF);
    tx_buf[24] = (uint8_t)((te >> 24) & 0xFF);
    tx_buf[25] = (uint8_t)(ee & 0xFF);
    tx_buf[26] = (uint8_t)((ee >> 8)  & 0xFF);
    tx_buf[27] = (uint8_t)((ee >> 16) & 0xFF);
    tx_buf[28] = (uint8_t)((ee >> 24) & 0xFF);
    tx_buf[29] = 0x00;
    tx_buf[30] = 0x00;
    tx_buf[31] = CRC8_Calc(tx_buf, 31);

    /* 重装 DMA */
    DMA_Cmd(DMA1_Channel4, DISABLE);
    DMA1_Channel4->CMAR  = (uint32_t)tx_buf;
    DMA1_Channel4->CNDTR = FRAME_LEN;
    tx_busy = 1;
    DMA_Cmd(DMA1_Channel4, ENABLE);
}
