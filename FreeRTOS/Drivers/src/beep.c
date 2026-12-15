#include "beep.h"
#include "tim.h"

#define STD_CODE 1

#if STD_CODE
/*初始化蜂鸣器 --》 初始化PG7*/
void beep_init(void){
	 GPIO_InitTypeDef gpio_instrcut;
	//1、开启对应的时钟  rcc.c文件都是关于时钟相关的库函数
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOG,ENABLE);
	gpio_instrcut.GPIO_Mode=GPIO_Mode_Out_PP;
	gpio_instrcut.GPIO_Pin=GPIO_Pin_7;
	gpio_instrcut.GPIO_Speed=GPIO_Speed_50MHz;
	//2、调用库函数初始化对应GPIO
	GPIO_Init(GPIOG,&gpio_instrcut);
	//给G7一个默认的电平状态
	//GPIO_ResetBits(GPIOG, GPIO_Pin_7);
	GPIO_WriteBit(GPIOG, GPIO_Pin_7,Bit_RESET);
}

//打开蜂鸣器
void BEEP_ON(void){
	GPIO_WriteBit(GPIOG, GPIO_Pin_7,Bit_SET);
	//GPIO_SetBits(GPIOG, GPIO_Pin_7);
}
//关闭蜂鸣器
void BEEP_OFF(void){
	GPIO_WriteBit(GPIOG, GPIO_Pin_7,Bit_RESET);
	//GPIO_ResetBits(GPIOG, GPIO_Pin_7);
}
#else 
//使用寄存器开发方式驱动蜂鸣器

void beep_init(void){
	//开启对应的时钟  将第8位置1
		RCC->APB2ENR |=(1<<8);  //|= 不影响其他位
	//设置GPIO的模式  通用推挽输出
	GPIOG->CRL &=~(0xF<<28);  // &=~ 清零
	GPIOG->CRL |= (0x3<<28);
	//默认IO电平为低电平
	//GPIOG->ODR &=~(1<<7);
	GPIOG->BRR |= (1<<7);
}
//打开蜂鸣器
void BEEP_ON(void){
	GPIOG->BSRR |=(1<<7);
}
//关闭蜂鸣器
void BEEP_OFF(void){
	//GPIOG->ODR &=~(1<<7);
	GPIOG->BRR |= (1<<7);
}

#endif
