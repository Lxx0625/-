/**
 * @file  uart_dma.h
 */
#ifndef __UART_DMA_H__
#define __UART_DMA_H__

#include "stm32f10x.h"

void UART_DMA_Init(void);
void UART_SendFrame(float wind,
                    float teng_v, float teng_i, float teng_p,
                    float emg_v,  float emg_i,  float emg_p,
                    float total_p, uint8_t mode,
                    float teng_e_mwh, float emg_e_mwh);

#endif /* __UART_DMA_H__ */
