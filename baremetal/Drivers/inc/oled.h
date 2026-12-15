#ifndef _OLED_H_
#define _OLED_H_


#include "stm32f10x.h"
#include "spi.h"
#include "tim.h"


#define OLED_CMD  0  //写命令
#define OLED_DATA 1  //写数据

// DC控制
#define OLED_DC_Set()   GPIO_SetBits(GPIOB, GPIO_Pin_5)
#define OLED_DC_Clr()   GPIO_ResetBits(GPIOB, GPIO_Pin_5)

#define SPI_MODE_0   0//初始电平为低,第一个上升沿采样
#define SPI_MODE_3   3//初始电平为高,第二个上升沿采样
#define oled_cs_off()	GPIO_SetBits(GPIOG,GPIO_Pin_4)
#define oled_cs_on()	GPIO_ResetBits(GPIOG,GPIO_Pin_4)

uint8_t OLED_WriteChineseFromW25Q(uint8_t page, uint8_t column, uint8_t index);//从w25q128读取汉字

void OLED_Display_Off(void);
void OLED_Display_On(void);
void OLED_Clear(void);
void OLED_Init(void);
void OLED_WriteCmd(uint8_t cmd);
void OLED_WriteData(uint8_t data);
void OLED_ShowChar_6x8(uint8_t page, uint8_t column, char ch);
void OLED_ShowString_6x8(uint8_t page, uint8_t column, char *str, uint8_t mode);
void OLED_ShowChar_8x16(uint8_t page, uint8_t column, char ch);
void OLED_ShowString_8x16(uint8_t page, uint8_t column, char *str, uint8_t mode);
void OLED_ShowChinese_16x16(uint8_t page, uint8_t column, uint8_t index);
void OLED_ShowChineseString(uint8_t page, uint8_t column, uint8_t *indexes, uint8_t len, uint8_t mode);
void OLED_ShowImage(const unsigned char *img);
void OLED_Update(void);
#endif
