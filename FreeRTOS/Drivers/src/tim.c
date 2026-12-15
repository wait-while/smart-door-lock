#include "tim.h"
#include "key.h"   // 定时器中断里扫描矩阵键盘
#include "freeRTOS.h" 

//用tim6做一个一毫秒溢出的延时
void tim6_delay_ms(uint32_t nms){
	TIM_TimeBaseInitTypeDef tim6_instruct;//定义一个定时器结构体
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM6,ENABLE);//开启tim6的时钟
	
	//tim6_instruct.TIM_ClockDivision   //滤波分频系数
	tim6_instruct.TIM_CounterMode=TIM_CounterMode_Up;//计数模式
	tim6_instruct.TIM_Period=1000-1;//arr      arr*psc/72M=t
	tim6_instruct.TIM_Prescaler=72-1;//psc
	//tim6_instruct.TIM_RepetitionCounter  //高级定时器，重复计数参数tim6为基本定时器无该功能
	TIM_TimeBaseInit(TIM6,&tim6_instruct);//初始化tim6
	
	TIM_ClearFlag(TIM6,TIM_FLAG_Update);//清除更新标志位
	TIM_Cmd(TIM6,ENABLE);//开启定时器
	
	while(nms--){//等待对应毫秒数
		while(TIM_GetFlagStatus(TIM6,TIM_FLAG_Update)!=SET);//等待溢出
		TIM_ClearFlag(TIM6,TIM_FLAG_Update);//每次溢出，清除更新标志位
	}
	TIM_Cmd(TIM6,DISABLE);//关闭定时器
}
//static volatile uint32_t system_tick = 0;
//void TIM7_IRQHandler(void) {
//    if(TIM_GetITStatus(TIM7, TIM_IT_Update) != RESET) {
//        system_tick++;
////        Key_Scan_NonBlocking();   // 每1ms扫描一次矩阵键盘，独立于主循环
//        TIM_ClearITPendingBit(TIM7, TIM_IT_Update);
//    }
//}

void Timer7_Init(void) {
    TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;
    NVIC_InitTypeDef NVIC_InitStructure;
    
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM7, ENABLE);
    
    TIM_TimeBaseStructure.TIM_Period = 9;
    TIM_TimeBaseStructure.TIM_Prescaler = 7199;
    TIM_TimeBaseStructure.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInit(TIM7, &TIM_TimeBaseStructure);
    
    TIM_ITConfig(TIM7, TIM_IT_Update, ENABLE);
    
    NVIC_InitStructure.NVIC_IRQChannel = TIM7_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 0;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);
    
    TIM_Cmd(TIM7, ENABLE);
}

uint32_t GetTick(void) {
    return xTaskGetTickCount();
}

void Delay_Ms(uint32_t ms) {
    tim6_delay_ms(ms);
}



//PB6
void TIM4_CH1_Init(uint16_t arr , uint16_t psc)
{
	GPIO_InitTypeDef GPIO_InitStructure;
	TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;
	TIM_OCInitTypeDef TIM_OCInitStructure;
	
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM4 , ENABLE);//定时器TIM4挂载在APB1总线上
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB | RCC_APB2Periph_AFIO, ENABLE);//使能GPIO外设时钟
		
	GPIO_InitStructure.GPIO_Pin		=	GPIO_Pin_6;
	GPIO_InitStructure.GPIO_Mode	=	GPIO_Mode_AF_PP;
	GPIO_InitStructure.GPIO_Speed	=	GPIO_Speed_50MHz;
	GPIO_Init(GPIOB , &GPIO_InitStructure);
	
	TIM_TimeBaseStructure.TIM_Prescaler					=	psc-1;//预分频值
	TIM_TimeBaseStructure.TIM_Period						=	arr-1;//自动重装载值
	TIM_TimeBaseStructure.TIM_ClockDivision			=	0;//设置时钟分割：TDTS = Tik_Tim
	TIM_TimeBaseStructure.TIM_CounterMode				=	TIM_CounterMode_Up;//设置TIM为向上计数模式
	TIM_TimeBaseInit(TIM4 , &TIM_TimeBaseStructure);
	
	//配置定时器TIM4为PWM模式
	TIM_OCInitStructure.TIM_OCMode			=	TIM_OCMode_PWM1;//选择定时器模式PWM1：TIM脉冲宽度调制模式
	TIM_OCInitStructure.TIM_OCPolarity	=	TIM_OCPolarity_High;//输出级性为高
	TIM_OCInitStructure.TIM_OutputState	= TIM_OutputState_Enable;//打开比较输出使能
	TIM_OC1Init(TIM4 , &TIM_OCInitStructure);
	TIM_OC1PreloadConfig(TIM4 , TIM_OCPreload_Enable);//使能TIM4在CCR上的预装载寄存器
	
	TIM_Cmd(TIM4 , ENABLE);//总闸	
}
void sg92r_turn_angle(uint8_t angle) 
{ 
    // 根据角度计算比较寄存器值
    uint16_t compare_value = 5 + ((20 * angle) / 180);//0.5<(compare_value/arr)*T<2.5
    // 设置比较寄存器1的值
    TIM_SetCompare1(TIM4, compare_value);
}
