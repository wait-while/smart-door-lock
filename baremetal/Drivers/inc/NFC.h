#ifndef __NFC_H_
#define __NFC_H_

#include "stm32f10x.h"   
#include "stdio.h" 
#include "tim.h"

#define NFC_STATUS_NO_CARD     0   // 没卡或读取失败
#define NFC_STATUS_SUCCESS     1   // 刷卡成功（合法卡）
#define NFC_STATUS_FAIL        2   // 刷卡失败（非法卡）
int ID_Compare(u8 *ID,u8 *ID_Psw);
int ID_Config(void);
#endif
