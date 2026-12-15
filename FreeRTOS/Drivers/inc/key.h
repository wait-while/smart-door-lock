#ifndef __KEY_H
#define __KEY_H

#include "stm32f10x.h"
#include <stdint.h>

// ========== 引脚宏定义 ==========
#define ROW1_PIN   GPIO_Pin_0
#define ROW2_PIN   GPIO_Pin_1
#define ROW3_PIN   GPIO_Pin_2
#define ROW4_PIN   GPIO_Pin_3

#define COL1_PIN   GPIO_Pin_4
#define COL2_PIN   GPIO_Pin_5
#define COL3_PIN   GPIO_Pin_6
#define COL4_PIN   GPIO_Pin_7

#define ROW_PORT   GPIOF
#define COL_PORT   GPIOF

// ========== 按键映射表 ==========
extern const char key_map[4][4];

// ========== 函数声明 ==========
void Key_GPIO_Config(void);          // 初始化键盘GPIO
void Key_Scan_NonBlocking(void);     // 非阻塞扫描（状态机）
char Key_GetPressed(void);           // 获取按键值（按一次返回一次）
char Key_GetPressed_Blocking(void);  // 阻塞式获取（等待按键，调试用）

#endif
