#ifndef __FINGER_H
#define __FINGER_H
#include "stm32f10x.h"

void Finger_Init(void);          // 指纹模块总初始化（USART2 57600 + PB7感应脚）

u8 Finger_Add(u16 id);           // 增加指纹：按两次手指录入到id，成功返回1，失败返回0
u8 Finger_Del(u16 id);           // 删除指定id指纹，成功返回1，失败返回0
u8 Finger_Check(void);           // 指纹核对：匹配成功返回1，无手指/不匹配/失败返回0
u8 Finger_Empty(void);           // 清空全部指纹，成功返回1，失败返回0

u16 Finger_GetID(void);          // 核对成功后取匹配到的ID
u16 Finger_GetScore(void);       // 核对成功后取匹配得分
u8  Finger_WAK(void);            // PB7感应脚：1=手指放上，0=无手指（注意：PB7被EEPROM占用，不建议用）
u8  Finger_DetectFinger(void);   // 基于AS608模块状态检测手指：1=有手指，0=无手指（不依赖WAK引脚，推荐）

#endif
