#ifndef _USART_H_
#define _USART_H_


#include "stm32f10x.h"


#define USART1_RECV_SIZE 50

extern int usart1_idle_flag;
extern uint8_t usart1_recv_buf[USART1_RECV_SIZE];
void usart1_init(uint32_t baud);
int usart1_putchar(uint8_t data);
uint8_t usart1_getchar(void);
void usart1_send_string(char *str);

#endif
