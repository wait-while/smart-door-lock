#include "stdio.h"
#include "usart.h"
#include "beep.h"
#include "tim.h"
#include "spi.h"
#include "w25q128.h"
#include "oled.h"
#include "oledfont.h"
#include "bmp.h"
#include "key.h"
#include "rc522.h"
#include "NFC.h"
#include "w25q_resource.h"
#include "password.h"
#include "menu.h"
#include "esp8266.h"
#include "finger.h"        // AS608 指纹模块（Finger_Init / Finger_Check / Finger_Add）

#define Write 0//与汉字库，图片库，同开同关

// 定义资源表
#if Write
const ResourceItem_t g_resources[] = {
    // ---- 图片资源 ----
    {
        .name = "BMP1",
        .type = RES_TYPE_IMAGE,
        .data = BMP1,                 // 来自 bmp.h
        .size = 1024,
        .w25q_addr = RES_IMAGE_BASE + 0 * RES_IMAGE_SIZE   // 第一张图片地址
    },
    {
        .name = "BMP2",
        .type = RES_TYPE_IMAGE,
        .data = BMP2,
        .size = 1024,
        .w25q_addr = RES_IMAGE_BASE + 1 * RES_IMAGE_SIZE   // 第二张图片地址
    },
    // 可以继续添加更多图片，注意地址递增

    // ---- 中文字库 ----
    {
        .name = "ChineseFont",
        .type = RES_TYPE_FONT_16,
        .data = (const uint8_t*)Hzk,   // 来自 oledfont.h
        .size = HZK_COUNT*32,
        .w25q_addr = RES_FONT_BASE     // 字库起始地址
    }
};
// 计算资源数量
#define RES_COUNT  (sizeof(g_resources) / sizeof(g_resources[0]))
#endif

// -------------------- 低功耗相关 --------------------
volatile uint32_t last_activity_tick = 0;   // 上次活动时间戳（来自 GetTick）
#define IDLE_TIMEOUT_MS   (30000)           // 30秒无操作进入 STOP
void Enter_StopMode(void);//休眠/重启函数

int main(void){
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
	uint32_t nfc_time=0;
	beep_init();
	usart1_init(115200);

	TIM4_CH1_Init(200,7200);//周期在0.5~2.5
	Key_GPIO_Config();
	Timer7_Init();
	w25q128_init();
	OLED_Init();
	RFID_Init();
	Lock_Init();
	Finger_Init();   // AS608 指纹模块初始化（USART2 57600 + WAK）——之前缺失导致指纹无响应
	USART3_Init(115200);
	// 尝试连接巴法云
	if (ESP8266_Connect_Bemfa()) {
			printf("巴法云连接成功！\r\n");
			BEEP_ON();
			Delay_Ms(500);
			BEEP_OFF();
	} else {
			printf("巴法云连接失败，请检查网络！\r\n");
	}
#if Write
	int32_t ret = W25Q_WriteResources(g_resources, RES_COUNT);
    if (ret > 0) {
        printf("资源写入成功，共 %d 字节\n", ret);
    } else {
        printf("资源写入失败！\n");
    }
#endif
		
	sg92r_turn_angle(0);//舵机初始角度
//	Menu_SetState(MENU_IDLE);
//	Menu_Refresh();
//	W25Q_DisplayImage(0);
	last_activity_tick = GetTick();   // 启动后立即记录
	uint8_t sleep_flag=0;//手动睡眠标志位
		while(1){
			Key_Scan_NonBlocking();
			char a = Key_GetPressed();
			if(a != 0){
					last_activity_tick = GetTick();   // 更新活动时间
					// 全部按键交给门锁状态机：
					// 数字→密码输入；B→指纹添加；C→指纹检测；A/D→指纹添加模式调ID
					Lock_Process_Key(a);
			}
			Lock_Update();   // 这里会统一处理自动关门和 NFC 失败恢复
			// ====== NFC 轮询 ======
			if((GetTick() - nfc_time) > 1000){
					uint8_t ret = ID_Config();   // 尝试读取卡片
					nfc_time = GetTick();

					if(ret == NFC_STATUS_SUCCESS){
							// 刷卡成功 → 调用门锁的 NFC 开门函数
							last_activity_tick = GetTick();   // 更新活动时间
							Lock_NFC_Open();
					} else if(ret == NFC_STATUS_FAIL) {
							// 非法卡 → 调用门锁的 NFC 失败函数
							last_activity_tick = GetTick();   // 更新活动时间
							Lock_NFC_Fail();
					}
					// ret == NFC_STATUS_NO_CARD 时不做任何事
			}
			
			 // ====== 巴法云心跳 ======
			if (ESP8266_IsConnected() && (GetTick() - last_heartbeat) > 50000) {
					ESP8266_Heartbeat();
					last_heartbeat = GetTick();
			}
			
			static uint32_t beep_tick = 0;
			if (ESP8266_ProcessMessage()) {
					char *msg = ESP8266_GetLastMessage();
					printf("收到远程指令: %s\r\n", msg);
					last_activity_tick = GetTick();   // 更新活动时间
					// 解析指令
					if (strcmp(msg, "open") == 0) {
							// 调用远程开门函数（走状态机）
							Lock_Remote_Open();
							// 蜂鸣器反馈（非阻塞）
							BEEP_ON();
							beep_tick = GetTick();
					} else if (strcmp(msg, "close") == 0) {
							if (Lock_IsUnlocked()) {
									sg92r_turn_angle(0);
									Menu_ShowMessage("Remote Close");
							}
					} else if (strcmp(msg, "sleep") == 0) {
							sleep_flag=1;
					} else {
							// 未知指令，仅打印
							printf("未知指令: %s\r\n", msg);
					}
			}

			// 蜂鸣器非阻塞关闭（200ms后自动关）
			if (beep_tick != 0 && (GetTick() - beep_tick) > 200) {
					BEEP_OFF();
					beep_tick = 0;
			}
			if (sleep_flag==1||(GetTick() - last_activity_tick) >= IDLE_TIMEOUT_MS) {
					sleep_flag=0;
            Enter_StopMode();   // 唤醒后继续
        }
		}
}

#include "stm32f10x_pwr.h"//低功耗
#include "stm32f10x_exti.h"

void Enter_StopMode(void) {
    // 1. 关闭屏幕（省电）
    OLED_Display_Off();

    // 2. 关闭不必要的时钟（保留 EXTI 所需 GPIO 时钟）
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_SPI2, DISABLE);   // OLED/RC522 SPI
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART3, DISABLE); // ESP8266
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM4, DISABLE);   // 舵机 PWM
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM7, DISABLE);   // 系统 tick 定时器（唤醒后重新开）
    // 注意：不要关闭 GPIOA 时钟，PA0 需要用于唤醒

    // 3. 配置 PA0 上升沿唤醒（默认低电平，按键接高电平）
    GPIO_InitTypeDef GPIO_InitStructure;
    EXTI_InitTypeDef EXTI_InitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPD;   // 内部下拉，按键接 VCC 时按下产生上升沿
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    GPIO_EXTILineConfig(GPIO_PortSourceGPIOA, GPIO_PinSource0);
    EXTI_ClearITPendingBit(EXTI_Line0);
    EXTI_InitStructure.EXTI_Line = EXTI_Line0;
    EXTI_InitStructure.EXTI_Mode = EXTI_Mode_Interrupt;
    EXTI_InitStructure.EXTI_Trigger = EXTI_Trigger_Rising;   // 上升沿唤醒
    EXTI_InitStructure.EXTI_LineCmd = ENABLE;
    EXTI_Init(&EXTI_InitStructure);

    NVIC_EnableIRQ(EXTI0_IRQn);
    NVIC_SetPriority(EXTI0_IRQn, 0);   // 可设为较低优先级

    // 4. 进入 STOP 模式（低功耗稳压器）
    PWR_EnterSTOPMode(PWR_Regulator_LowPower, PWR_STOPEntry_WFI);

    // ========== 唤醒后从这里继续执行 ==========

    // 5. 恢复系统时钟（外部晶振）
    SystemInit();
		
		NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    // 6. 重新初始化必要外设（注意不要重置门锁状态）
    beep_init();
    usart1_init(115200);           // 串口调试
    TIM4_CH1_Init(200, 7200);      // 舵机 PWM
    w25q128_init();                // SPI Flash
    OLED_Init();                   // 屏幕（内部会开启显示）
    RFID_Init();                   // RC522
    Finger_Init();                 // 指纹模块
    USART3_Init(115200);           // ESP8266 串口
    // 注意：不调用 Lock_Init()，以免重置门锁状态

    // 7. 重新开启 TIM7（系统 tick）
    Timer7_Init();

    // 8. 如果需要，重新连接 WiFi（这里可选，或放到主循环中定时重连）
    // 可以设置一个标志，在主循环中尝试重连，避免阻塞唤醒流程
    // 简单起见，可以直接调用（但可能耗时）
    uint8_t temp=ESP8266_Connect_Bemfa();   // 如果需要，取消注释
		if(temp==1){
			BEEP_ON();
			Delay_Ms(500);
			BEEP_OFF();
		}
    // 9. 更新活动时间，防止立即再次休眠
    last_activity_tick = GetTick();

    // 10. 点亮屏幕（OLED_Init 内部已开，但可确保）
    OLED_Display_On();
		
}
void EXTI0_IRQHandler(void) {
    if (EXTI_GetITStatus(EXTI_Line0) != RESET) {
        EXTI_ClearITPendingBit(EXTI_Line0);
        // 无需其他操作，唤醒后自动回到主循环
    }
}
