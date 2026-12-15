#ifndef __BITBAND_H__
#define __BITBAND_H__

#include "stm32f10x.h"

/*下面的映射公式给出了别名区中的每个字是如何对应位带区的相应位的：
bit_word_addr = bit_band_base + (byte_offset x 32) + (bit_number × 4) 
其中：
bit_word_addr是位段别名区存储器中的地址，它映射到某个目标位。
bit_band_base是位段别名区的起始地址。  （位段别名区基地址） 
byte_offset是包含目标位的字节在位段里的序号 (寄存器地址相对于（位段区）外设基地址的偏移量)
bit_number是目标位所在位置(0-31)
*/
// a+b*5   (a+b)*5
#define BIT_WORD_ADDR(bit_band_base,byte_offset,bit_number) \
				((uint32_t)(bit_band_base) + ((uint32_t)(byte_offset)*32) + ((uint32_t)(bit_number)*4))

//假设传入GPIOA->ODR  0x4001080C  
//0x4001080C & 0xF0000000 =0x40000000 (位段区基地址)
//位段别名区基地址=0x40000000+0x2000000=0x42000000(bit_band_base)
//byte_offset  0x4001080C &0x000FFFFF =0x1080C
#define BIT_TO_ALIAS(addr,bit_number) \
				BIT_WORD_ADDR( \
				(((uint32_t)(addr)&0xF0000000)+0x2000000), \
				(uint32_t)(addr) & 0x000FFFFF , \
				bit_number \
				)
//GPIOA->IDR寄存器对应位在位段别名区的地址
#define PPAin(bit_number)  ((volatile uint32_t *)BIT_TO_ALIAS(&GPIOA->IDR,bit_number))
#define PPBin(bit_number)  ((volatile uint32_t *)BIT_TO_ALIAS(&GPIOB->IDR,bit_number))
#define PPCin(bit_number)  ((volatile uint32_t *)BIT_TO_ALIAS(&GPIOC->IDR,bit_number))
#define PPDin(bit_number)  ((volatile uint32_t *)BIT_TO_ALIAS(&GPIOD->IDR,bit_number))
#define PPEin(bit_number)  ((volatile uint32_t *)BIT_TO_ALIAS(&GPIOE->IDR,bit_number))
#define PPFin(bit_number)  ((volatile uint32_t *)BIT_TO_ALIAS(&GPIOF->IDR,bit_number))
#define PPGin(bit_number)  ((volatile uint32_t *)BIT_TO_ALIAS(&GPIOG->IDR,bit_number))
	
#define PAin(bit_number)   (*PPAin(bit_number))
#define PBin(bit_number)   (*PPBin(bit_number))
#define PCin(bit_number)   (*PPCin(bit_number))
#define PDin(bit_number)   (*PPDin(bit_number))
#define PEin(bit_number)   (*PPEin(bit_number))
#define PFin(bit_number)   (*PPFin(bit_number))
#define PGin(bit_number)   (*PPGin(bit_number))
//每一个端口的ODR在位段别名区的地址
#define PPAout(bit_number)  ((volatile uint32_t *)BIT_TO_ALIAS(&GPIOA->ODR,bit_number))
#define PPBout(bit_number)  ((volatile uint32_t *)BIT_TO_ALIAS(&GPIOB->ODR,bit_number))
#define PPCout(bit_number)  ((volatile uint32_t *)BIT_TO_ALIAS(&GPIOC->ODR,bit_number))
#define PPDout(bit_number)  ((volatile uint32_t *)BIT_TO_ALIAS(&GPIOD->ODR,bit_number))
#define PPEout(bit_number)  ((volatile uint32_t *)BIT_TO_ALIAS(&GPIOE->ODR,bit_number))
#define PPFout(bit_number)  ((volatile uint32_t *)BIT_TO_ALIAS(&GPIOF->ODR,bit_number))
#define PPGout(bit_number)  ((volatile uint32_t *)BIT_TO_ALIAS(&GPIOG->ODR,bit_number))	
	
#define PAout(bit_number)  (*PPAout(bit_number))
#define PBout(bit_number)  (*PPBout(bit_number))
#define PCout(bit_number)  (*PPCout(bit_number))
#define PDout(bit_number)  (*PPDout(bit_number))
#define PEout(bit_number)  (*PPEout(bit_number))
#define PFout(bit_number)  (*PPFout(bit_number))
#define PGout(bit_number)  (*PPGout(bit_number))

//GPIOG->BSRR ？
#define PPGBSRR(bit_number)  ((volatile uint32_t *)BIT_TO_ALIAS(&GPIOG->BSRR,bit_number))
#define PGBSRR(bit_number)	 (*PPGBSRR(bit_number))

#endif



