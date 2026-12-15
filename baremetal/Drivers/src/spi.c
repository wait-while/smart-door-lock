#include "spi.h"

//mode 0  3
void spi2_init(uint8_t mode){
	GPIO_InitTypeDef  gpio_instruct;
	SPI_InitTypeDef		spi2_instruct;
	//开启时钟
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB|RCC_APB2Periph_AFIO, ENABLE);
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_SPI2, ENABLE);
	//初始化GPIO    SCL PB13、MOSI PB15、MISO  PB14
	gpio_instruct.GPIO_Mode=GPIO_Mode_AF_PP;
	gpio_instruct.GPIO_Pin=GPIO_Pin_13|GPIO_Pin_15;
	gpio_instruct.GPIO_Speed=GPIO_Speed_50MHz;
	GPIO_Init(GPIOB, &gpio_instruct);
	gpio_instruct.GPIO_Mode=GPIO_Mode_IN_FLOATING;
	gpio_instruct.GPIO_Pin=GPIO_Pin_14;
	GPIO_Init(GPIOB, &gpio_instruct);
	//初始化SPI
	spi2_instruct.SPI_BaudRatePrescaler=SPI_BaudRatePrescaler_2; //SPI的分频系数
	spi2_instruct.SPI_CPHA=mode?SPI_CPHA_2Edge:SPI_CPHA_1Edge;//时钟相位  最好通过参数进行决定
	spi2_instruct.SPI_CPOL=mode?SPI_CPOL_High:SPI_CPOL_Low;	 //时钟极性   
	spi2_instruct.SPI_CRCPolynomial=7;//CRC多项式校验
	spi2_instruct.SPI_DataSize=SPI_DataSize_8b;//数据传输长度
	spi2_instruct.SPI_Direction=SPI_Direction_2Lines_FullDuplex;
	spi2_instruct.SPI_FirstBit=SPI_FirstBit_MSB;
	spi2_instruct.SPI_Mode=SPI_Mode_Master;//主从模式
	spi2_instruct.SPI_NSS=SPI_NSS_Soft;//软件控制片选线
	SPI_Init(SPI2, &spi2_instruct);
	//启动SPI
	SPI_Cmd(SPI2, ENABLE);
}
//spi发送和接收数据
uint8_t spi2_read_write(uint8_t data){
		//等待可发送数据标志位 TXE
		while(SPI_I2S_GetFlagStatus(SPI2, SPI_I2S_FLAG_TXE)==RESET){};
		//发送数据
		SPI_I2S_SendData(SPI2, data);
		//等待接收数据寄存器非空 RXNE
		while(SPI_I2S_GetFlagStatus(SPI2, SPI_I2S_FLAG_RXNE)==RESET){};
		//接收数据
		return SPI_I2S_ReceiveData(SPI2);
}


