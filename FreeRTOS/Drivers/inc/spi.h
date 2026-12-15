#ifndef __SPI_H__
#define __SPI_H__

#include "stm32f10x.h"


uint8_t spi2_read_write(uint8_t data);
void spi2_init(uint8_t mode);

#endif

