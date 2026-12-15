#include "usart.h"
#include "freeRTOS.h" 
#include "semphr.h"

//创建一个数组，用作数据缓冲区
uint8_t usart1_recv_buf[USART1_RECV_SIZE];
int usart1_get_index=0;//要处理的数据的下标索引
int usart1_recv_index=0;//要处理的数据的下标索引
int usart1_idle_flag=0;//空闲标志位，若为1则说明数据接受完，可以进行数据处理
void usart1_init(uint32_t baud){
	
	GPIO_InitTypeDef 		gpio_instruct;
	USART_InitTypeDef		usart1_instruct;
	NVIC_InitTypeDef    nvic_instruct;
	DMA_InitTypeDef			dma_instruct;
	
	//开启串口与GPIOA的时钟
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1|RCC_APB2Periph_GPIOA,ENABLE);
	//开启DMA时钟
	RCC_AHBPeriphClockCmd(RCC_AHBPeriph_DMA1, ENABLE);
	
	//初始化GPIO-9
	gpio_instruct.GPIO_Mode=GPIO_Mode_AF_PP;//发送数据的引脚,数据来源不是cpu，是外设，复用推挽输出
	gpio_instruct.GPIO_Pin=GPIO_Pin_9;
	gpio_instruct.GPIO_Speed=GPIO_Speed_50MHz;
	GPIO_Init(GPIOA, &gpio_instruct);
	//PA10
	gpio_instruct.GPIO_Mode=GPIO_Mode_IPU; //上拉输入,在串口通信协议中，空闲状态时高电平
	gpio_instruct.GPIO_Pin=GPIO_Pin_10;
	GPIO_Init(GPIOA, &gpio_instruct);
	
	//初始化串口
	usart1_instruct.USART_BaudRate=baud;//波特率
	usart1_instruct.USART_Mode=USART_Mode_Tx|USART_Mode_Rx;//发送与接受模式
	usart1_instruct.USART_Parity=USART_Parity_No; //没有校验位
	usart1_instruct.USART_StopBits=USART_StopBits_1;//一位停止位
	usart1_instruct.USART_WordLength=USART_WordLength_8b; //8位数据位
	usart1_instruct.USART_HardwareFlowControl=USART_HardwareFlowControl_None;//硬件流控
	USART_Init(USART1,&usart1_instruct);
	
	//初始化NVIC
	nvic_instruct.NVIC_IRQChannel=USART1_IRQn;
	nvic_instruct.NVIC_IRQChannelCmd=ENABLE;
	nvic_instruct.NVIC_IRQChannelPreemptionPriority=1;
	nvic_instruct.NVIC_IRQChannelSubPriority=0;
	NVIC_Init(&nvic_instruct);
	
	//开启串口的哪些中断   
	USART_ITConfig(USART1,USART_IT_RXNE,ENABLE); //DMA会操作该标志位，CPU也会操作该标志位
	USART_ITConfig(USART1,USART_IT_IDLE,ENABLE);
	
	//初始化DMA(配置前先关闭)（使用DMA去搬运数据则不需要串口接收中断进行处理）
	DMA_DeInit(DMA1_Channel5);//关闭DMA1通道15
	dma_instruct.DMA_BufferSize=USART1_RECV_SIZE;//搬运数据总大小
	dma_instruct.DMA_DIR=DMA_DIR_PeripheralSRC;//搬运方向,外设作为源    DMA_DIR_PeripheralDST外设作为目标
	dma_instruct.DMA_M2M=DMA_M2M_Disable;//是否开启内存到内存搬运
	dma_instruct.DMA_MemoryBaseAddr=(uint32_t)usart1_recv_buf;//内存地址
	dma_instruct.DMA_MemoryDataSize=DMA_MemoryDataSize_Byte;//内存数据大小
	dma_instruct.DMA_MemoryInc=DMA_MemoryInc_Enable;//内存地址是否增长
	dma_instruct.DMA_Mode=DMA_Mode_Circular;//DMA模式    DMA_Mode_Normal正常模式
	dma_instruct.DMA_PeripheralBaseAddr=(uint32_t)&(USART1->DR);//外设地址
	dma_instruct.DMA_PeripheralDataSize=DMA_PeripheralDataSize_Byte;//外设数据大小
	dma_instruct.DMA_PeripheralInc=DMA_PeripheralInc_Disable;//外设地址是否增长
	dma_instruct.DMA_Priority=DMA_Priority_High;//DMA优先级
	DMA_Init(DMA1_Channel5,&dma_instruct);
	
	
	//串口的什么事件会触发DMA
	USART_DMACmd(USART1,USART_DMAReq_Rx, ENABLE);
	
	//打开串口
	USART_Cmd(USART1,ENABLE);
	
	//打开DMA
//	DMA_Cmd(DMA1_Channel5,ENABLE);
}
void USART1_IRQHandler(void){
	//判断是什么标志位触发的中断,该中断触发表示接收数据寄存器不为空
	if(USART_GetITStatus(USART1, USART_IT_RXNE)==SET){
	//中断业务处理逻辑
		usart1_recv_buf[usart1_recv_index++]=USART_ReceiveData(USART1);   //读取了DR寄存器 清空了USART_IT_RXNE标志位
		if(usart1_recv_index>=USART1_RECV_SIZE){ //避免越界
		usart1_recv_index=usart1_idle_flag=0;
		}
		USART_ClearITPendingBit(USART1,USART_IT_RXNE);
	}else if(USART_GetITStatus(USART1, USART_IT_IDLE)==SET){
		USART_ReceiveData(USART1);
//		uint16_t remain = DMA_GetCurrDataCounter(DMA1_Channel5);
//    usart1_recv_index = USART1_RECV_SIZE - remain; // 本次接收到的字节数
//		usart1_get_index=0;
		usart1_idle_flag=1;
	}
}



//发送数据
int usart1_putchar(uint8_t data){
	//当发送数据寄存器为空时等待，有数据就发送
	while(USART_GetFlagStatus(USART1,USART_FLAG_TXE)==RESET);
	USART_SendData(USART1,data);
	return data;
}


//输出字符串的函数
void usart1_send_string(char *str){
	while(*str !='\0'){//当字符串不为\0时一直发送
		usart1_putchar(*str);
		str++;
	}
}

//接收数据
uint8_t usart1_getchar(void){
	uint8_t data;
	//等待接收数据寄存器非空,当接收数据寄存器为空时候等待，有数据就接收
	while(usart1_get_index>=usart1_recv_index){};
	data=usart1_recv_buf[usart1_get_index++];
	if(usart1_get_index>=usart1_recv_index){
		usart1_get_index=usart1_recv_index=0;
	}
	return data;
}

extern QueueHandle_t printf_mutex;
//printf底层调用的函数
int fputc(int data){
	if(xSemaphoreTake(printf_mutex,portMAX_DELAY)==pdTRUE){
		usart1_putchar(data);
		xSemaphoreGive(printf_mutex);
	}
	return data;
}

//scanf底层调用的函数
int fgetc(void){
	return usart1_getchar();
}
