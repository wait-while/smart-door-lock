#ifndef __W25Q128_H__
#define __W25Q128_H__

#include "stm32f10x.h"
#include "spi.h"
#include "bitband.h"

#define W25Q128_PAGE_SIZE		256
#define W25Q128_CHIP_SIZE		(16*1024*1024)   

#define SPI_MODE_0   0
#define SPI_MODE_3   3

#define SPI_CS			 	 		 PBout(12)
#define SPI_CS_ENABLE()	 	 SPI_CS=0
#define SPI_CS_DISABLE()	 SPI_CS=1

#define W25Q128_CMD_ID		 					 0x90
#define W25Q128_CMD_WRITE_ENABLE		 0x06
#define W25Q128_CMD_SECTOR_ERASE		 0x20
#define W25Q128_CMD_READ_SR1				 0x05
#define W25Q128_CMD_WRITE_PAGE			 0x02
#define W25Q128_CMD_READ			 			 0x03
void w25q128_init(void);
uint16_t w25q128_get_id(void);

uint8_t w25q128_read_sr1(void);
void sector_erase(uint32_t addr);
int w25q128_write_page(char *buf,uint16_t size,uint32_t addr);
int w25q128_read(char *buf,uint16_t size,uint32_t addr);
int w25q128_write_plus(char *buf,uint16_t size,uint32_t addr);
#endif

