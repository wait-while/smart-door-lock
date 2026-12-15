#include "w25q128.h"

void w25q128_init(void){
	GPIO_InitTypeDef gpio_instruct;
	//初始化片选信号线  PB12
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
	gpio_instruct.GPIO_Mode=GPIO_Mode_Out_PP;
	gpio_instruct.GPIO_Pin=GPIO_Pin_12;
	gpio_instruct.GPIO_Speed=GPIO_Speed_50MHz;
	GPIO_Init(GPIOB, &gpio_instruct);
	//初始化SPI2
	spi2_init(SPI_MODE_0);
	//拉高片选线
	SPI_CS_DISABLE();
}

uint16_t w25q128_get_id(void){
	uint16_t id;
	//拉低片选线
	SPI_CS_ENABLE();
	//发送0x90命令
	spi2_read_write(W25Q128_CMD_ID);
	//发送0x000000数据
	spi2_read_write(0x00);
	spi2_read_write(0x00);
	spi2_read_write(0x00);
	//接收两个字节的数据
	//高位是厂商ID，低位是设备ID
	id=spi2_read_write(0x00);
	id<<=8;
	id |= spi2_read_write(0x00);
	//拉高片选线
	SPI_CS_DISABLE();
	return id;
}
void write_enable(void){
	//拉低片选线
	SPI_CS_ENABLE();
	//发送0x06命令
	spi2_read_write(W25Q128_CMD_WRITE_ENABLE);
	//拉高片选线
	SPI_CS_DISABLE();
}
//读取SR1状态寄存器
uint8_t w25q128_read_sr1(void){
	uint8_t sr1;
	//拉低片选线
	SPI_CS_ENABLE();
	//发送0x05命令
	spi2_read_write(W25Q128_CMD_READ_SR1);
	//接受返回的数据
	sr1=spi2_read_write(0x00);
	//拉高片选线
	SPI_CS_DISABLE();
	return sr1;
}
//扇区擦除
void sector_erase(uint32_t addr){
		//写使能
	write_enable();
		//拉低片选线
	SPI_CS_ENABLE();
		//发送0x20命令
	spi2_read_write(W25Q128_CMD_SECTOR_ERASE);
	//发送24位地址
	spi2_read_write(addr>>16);
	spi2_read_write(addr>>8);
	spi2_read_write(addr);
		//拉高片选线
	SPI_CS_DISABLE();
	//等待擦除完成
	while(w25q128_read_sr1()&0x01){};
}

//存入数据  指定存入的地址 存入多少数据  存入什么数据
int w25q128_write_page(char *buf,uint16_t size,uint32_t addr){
	uint16_t remain,i;
	//检查参数合法性
	if(!buf || size==0 || addr >= W25Q128_CHIP_SIZE) return -1;
	//计算当前页还有多少数据可以写入
	remain=W25Q128_PAGE_SIZE-(addr%W25Q128_PAGE_SIZE);
	if(remain<size) size=remain;  //截断操作
	//写使能
	write_enable();
	//拉低片选线
	SPI_CS_ENABLE();
	//发送命令0x02
	spi2_read_write(W25Q128_CMD_WRITE_PAGE);
	//发送24位地址
	spi2_read_write(addr>>16);
	spi2_read_write(addr>>8);
	spi2_read_write(addr);
	//循环发送数据
	for(i=0;i<size;i++){
			spi2_read_write(buf[i]);
	}
	//拉高片选线
		SPI_CS_DISABLE();
	//等待写入完成
	while(w25q128_read_sr1()&0x01){};
	//返回写入的数据数量
		return size;
}
//读出数据
int w25q128_read(char *buf,uint16_t size,uint32_t addr){
	int remain,i;
	//检查参数合法性
	if(!buf || size==0 || addr >= W25Q128_CHIP_SIZE) return -1;
	//计算当前片还有多少数据可以读
	remain=W25Q128_CHIP_SIZE-addr;
	if(remain<size) size=remain;
	//拉低片选线
	SPI_CS_ENABLE();
	//发送0x03命令
	spi2_read_write(W25Q128_CMD_READ);
	//发送24位地址
	spi2_read_write(addr>>16);
	spi2_read_write(addr>>8);
	spi2_read_write(addr);
	//循环读取数据
	for(i=0;i<size;i++){
			buf[i]=spi2_read_write(0x00);
	}
	//拉高片选线
	SPI_CS_DISABLE();
	//返回读取的数据数量
	return size;
}

//存入数据  指定存入的地址 存入多少数据  存入什么数据
int w25q128_write_plus(char *buf,uint16_t size,uint32_t addr){
	int remain;
	//检查参数合法性
	if(!buf || size==0 || addr >= W25Q128_CHIP_SIZE) return -1;
	int total_written=0; //写入数据总大小
	int current_size=size;
	uint32_t current_addr=addr;
	char *current_buf=buf;
	
	while(current_size>0){
		int write_len;
			//逻辑运算要比除法运算，至少少用三十以上的机器周期时间
			remain=W25Q128_PAGE_SIZE-(current_addr & (W25Q128_PAGE_SIZE-1));
		//确定本次循环要写入的数据长度
			write_len=(current_size<remain)?current_size:remain;
		//返回本次成功写入的数据数量
			int written=w25q128_write_page(current_buf,write_len,current_addr);
		//如果中途写入数据出现问题，则停止写入
			if(written!=write_len){
				return total_written;
			}
		//更新数据
		//写入数据的地址
		current_addr +=write_len;
		current_buf  +=write_len;
		current_size -=write_len;
		total_written +=write_len;
	}
	return total_written;
	
}
