#ifndef __USART2_H
#define __USART2_H
#include "stm32f10x.h"

#define USART2_MAX_RECV_LEN  400
#define USART2_MAX_SEND_LEN  400

extern u8   USART2_RX_BUF[USART2_MAX_RECV_LEN];  // 接收缓冲
extern u8   USART2_TX_BUF[USART2_MAX_SEND_LEN];  // 发送缓冲
extern vu16 USART2_RX_STA;     // bit15=一帧接收完成, bit14:0=长度

void usart2_init(u32 bound);   // 串口2初始化（内部已含TIM2 10ms判帧）
void u2_printf(char* fmt,...); // 串口2版printf（备用）

#endif
