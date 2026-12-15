#ifndef __BEEP_H__
#define __BEEP_H__

#include "stm32f10x.h"  //相当于stdio.h
#include "bitband.h"

//GPIOG->ODR => 7bit
#define BEEP					PGout(7)
#define BEEP_OPEN()   BEEP=1
#define BEEP_CLOSE()  BEEP=0


//初始化蜂鸣器外设
void beep_init(void);
void BEEP_OFF(void);
void BEEP_ON(void);

#endif
