#ifndef _TIM_H_
#define _TIM_H_


#include "stm32f10x.h"
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"

void tim6_delay_ms(uint32_t nms);

void Timer7_Init(void);          // 初始化定时器7
uint32_t GetTick(void);          // 获取当前时间戳（毫秒）
void Delay_Ms(uint32_t ms);      // 毫秒延时（阻塞式，调试用）
void TIM4_CH1_Init(uint16_t arr , uint16_t psc);//pwm
void sg92r_turn_angle(uint8_t angle);
#endif
