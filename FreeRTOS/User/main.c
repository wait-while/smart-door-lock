#include "stdio.h"
#include "usart.h"
#include "beep.h"
#include "tim.h"
#include "spi.h"
#include "w25q128.h"
#include "oled.h"
#include "key.h"
#include "rc522.h"
#include "NFC.h"
#include "password.h"
#include "menu.h"
#include "esp8266.h"
#include "finger.h"
#include "freeRTOS_door.h"   // 包含 FreeRTOS 启动函数

// 资源写入开关（保持原样）
#define Write 0

#if Write
#include "bmp.h"
#include "oledfont.h"
#include "w25q_resource.h"
const ResourceItem_t g_resources[] = {
    { .name = "BMP1", .type = RES_TYPE_IMAGE, .data = BMP1, .size = 1024,
      .w25q_addr = RES_IMAGE_BASE + 0 * RES_IMAGE_SIZE },
    { .name = "BMP2", .type = RES_TYPE_IMAGE, .data = BMP2, .size = 1024,
      .w25q_addr = RES_IMAGE_BASE + 1 * RES_IMAGE_SIZE },
    { .name = "ChineseFont", .type = RES_TYPE_FONT_16,
      .data = (const uint8_t*)Hzk, .size = HZK_COUNT*32,
      .w25q_addr = RES_FONT_BASE }
};
#define RES_COUNT  (sizeof(g_resources) / sizeof(g_resources[0]))
int32_t ret=0;
#endif

int main(void)
{
    // ---- 硬件初始化（全部保留） ----
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);   // 与 FreeRTOS 配置匹配
    beep_init();
    usart1_init(115200);
    TIM4_CH1_Init(200, 7200);          // PWM 舵机
    Key_GPIO_Config();
    // 不再需要 Timer7_Init()，系统 tick 由 FreeRTOS 的 SysTick 提供
    // Timer7_Init();   // 注释掉
    w25q128_init();
    OLED_Init();
    RFID_Init();
    Lock_Init();
    Finger_Init();
    USART3_Init(115200);
    sg92r_turn_angle(0);
#if Write
    ret = W25Q_WriteResources(g_resources, RES_COUNT);
#endif
	
	// ---- 启动 FreeRTOS（此函数不会返回） ----
    freertos_dome();
    // 永远不会执行到这里
    while(1);
}
