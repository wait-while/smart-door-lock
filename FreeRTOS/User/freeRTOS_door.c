#include "freeRTOS_door.h"
#include "task.h"
#include "stdio.h"

// 业务模块头文件
#include "w25q128.h"
#include "usart.h"
#include "rc522.h"
#include "oled.h"
#include "finger.h"

#include "key.h"
#include "password.h"
#include "menu.h"
#include "NFC.h"
#include "esp8266.h"
#include "beep.h"
#include "tim.h"          // 用于 GetTick()，已映射为 xTaskGetTickCount

/*==========================存入汉字资源====================================*/
//#include "w25q128.h"
//#include "w25q_resource.h"
//#include "spi.h"
//extern const ResourceItem_t g_resources[];
//extern int32_t ret;

// ---- 定义全局队列和信号量 ----
QueueHandle_t xKeyQueue;
QueueHandle_t xCmdQueue;
SemaphoreHandle_t xOLEDSemaphore;

// ---- 启动任务（创建所有应用任务） ----
void start_task(void *pvParameters);

#define START_TASK_STACK_SIZE  256
#define START_TASK_PRIO        1
TaskHandle_t start_task_handle;

volatile uint32_t last_activity_tick = 0;//休眠，上次操作时间
volatile uint32_t last_reconnect_attempt = 0;//上次重连时间
volatile uint8_t first_start = 0;//首次启动尝试重连WiFi
QueueHandle_t printf_mutex;   // 已在 usart.c 中声明
// ---- 启动 FreeRTOS ----
void freertos_dome(void)
{
    // 创建互斥量用于 printf（延续原设计）
    // 可以在此创建，也可放在 start_task 中，但为了尽早可用，放在这里
    
    printf_mutex = xSemaphoreCreateMutex();
    if (printf_mutex != NULL) printf("printf_mutex 创建成功\r\n");
    else printf("printf_mutex 创建失败\r\n");
//    if (ret > 0) printf("资源写入成功，共 %d 字节\n", ret);
//    else printf("资源写入失败！\n");	
    // 创建启动任务
    xTaskCreate( start_task,
                 "start_task",
                 START_TASK_STACK_SIZE,
                 NULL,
                 START_TASK_PRIO,
                 &start_task_handle );
    // 启动调度器
    vTaskStartScheduler();
    // 若返回则出错
    while(1);
}

// ---- 启动任务：创建队列、信号量和各功能任务 ----
void start_task(void *pvParameters)
{
    // 进入临界区，防止在创建过程中被中断打断
    taskENTER_CRITICAL();

    // 1. 创建同步对象
    xKeyQueue = xQueueCreate(10, sizeof(char));
    xCmdQueue = xQueueCreate(5, sizeof(uint8_t));
    xOLEDSemaphore = xSemaphoreCreateBinary();//通知刷新
	

    // 2. 创建功能任务（优先级：按键 > 状态机 > NFC/ESP8266 > OLED）
    xTaskCreate(KeyScanTask,   "KeyScan",   128, NULL, 3, NULL);
    xTaskCreate(LockStateTask, "LockState", 256, NULL, 2, NULL);
    xTaskCreate(NFCPollTask,   "NFC",       128, NULL, 2, NULL);
    xTaskCreate(ESP8266Task,   "ESP8266",   256, NULL, 1, NULL);
    xTaskCreate(OLEDUpdateTask,"OLED",      128, NULL, 1, NULL);
		first_start=1;//重连WiFi
		xTaskCreate(LowPowerTask, "LowPower", 128, NULL, 0, NULL);//休眠任务

    // 3. 删除启动任务
    vTaskDelete(NULL);

    taskEXIT_CRITICAL();
}

// ==================== 任务函数 ====================

/**
 * @brief 按键扫描任务：每 10ms 扫描一次，将按键值发送到队列
 */
void KeyScanTask(void *pvParameters)
{
    TickType_t xLastWakeTime = xTaskGetTickCount();
    char key;

    while(1)
    {
        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(10));
        Key_Scan_NonBlocking();
        key = Key_GetPressed();
        if (key != 0)
        {
						last_activity_tick = xTaskGetTickCount();   // 更新活动时间
            // 非阻塞发送，若队列满则丢弃（一般不会满）
            xQueueSend(xKeyQueue, &key, 0);
        }
    }
}

/**
 * @brief 门锁状态机任务：接收按键或命令事件，处理状态机，并定期调用 Lock_Update()
 */
void LockStateTask(void *pvParameters)
{
    char key;
    uint8_t cmd;

    while(1)
    {
        // 等待按键事件（阻塞 100ms，用于定期处理超时等）
        if (xQueueReceive(xKeyQueue, &key, pdMS_TO_TICKS(100)) == pdPASS)
        {
            Lock_Process_Key(key);
            // 通知 OLED 刷新
            xSemaphoreGive(xOLEDSemaphore);
						last_activity_tick = xTaskGetTickCount();   // 更新活动时间
        }

        // 检查命令队列（NFC/远程开门）
        if (xQueueReceive(xCmdQueue, &cmd, 0) == pdPASS)
        {
            if (cmd == 0x01) Lock_NFC_Open();
            else if (cmd == 0x02) Lock_Remote_Open();
            xSemaphoreGive(xOLEDSemaphore);
						last_activity_tick = xTaskGetTickCount();   // 更新活动时间
        }

        // 定期调用 Lock_Update() 处理超时自动关门、指纹检测等
        Lock_Update();

        // 注意：Lock_Update 内部若有阻塞延时，需改为基于时间戳判断，
        // 因为我们在任务中不能使用长时间循环。
        // 当前 Lock_Update 中使用了 GetTick() 比较时间，是安全的。
    }
}

/**
 * @brief NFC 轮询任务：每秒检测一次卡片
 */
void NFCPollTask(void *pvParameters)
{
    uint8_t ret;

    while(1)
    {
        vTaskDelay(pdMS_TO_TICKS(1000));
        ret = ID_Config();
        if (ret == NFC_STATUS_SUCCESS)
        {
            uint8_t cmd = 0x01;   // NFC 开门命令
            xQueueSend(xCmdQueue, &cmd, 0);
        }
        else if (ret == NFC_STATUS_FAIL)
        {
            // 刷卡失败，显示消息（触发 OLED 刷新）
            Menu_ShowMessage("NFC Fail");
            xSemaphoreGive(xOLEDSemaphore);
						last_activity_tick = xTaskGetTickCount();   // 更新活动时间
        }
        // 无卡则忽略
    }
}

/**
 * @brief ESP8266 网络任务：接收远程指令和发送心跳
 */
void ESP8266Task(void *pvParameters)
{
    char *msg;
    uint32_t last_heartbeat = xTaskGetTickCount();
		const uint32_t RECONNECT_INTERVAL=25000;
    while(1)
    {
        vTaskDelay(pdMS_TO_TICKS(100));   // 每 100ms 检查一次

        // 处理收到的消息
        if (ESP8266_ProcessMessage())
        {
            msg = ESP8266_GetLastMessage();
            if (strcmp(msg, "open") == 0)
            {
                uint8_t cmd = 0x02;   // 远程开门命令
                xQueueSend(xCmdQueue, &cmd, 0);
                // 蜂鸣反馈（非阻塞任务中可短暂阻塞）
                BEEP_ON();
                vTaskDelay(pdMS_TO_TICKS(200));
                BEEP_OFF();
								last_activity_tick = xTaskGetTickCount();   // 更新活动时间
            }
            else if (strcmp(msg, "close") == 0)
            {
                if (Lock_IsUnlocked())
                {
                    sg92r_turn_angle(0);
                    Menu_ShowMessage("Remote Close");
                    xSemaphoreGive(xOLEDSemaphore);
                }
								last_activity_tick = xTaskGetTickCount();   // 更新活动时间
            }
						else if (strcmp(msg, "sleep") == 0)
            {
								g_manual_sleep_flag=1;
										
            }
            else
            {
                printf("未知指令: %s\r\n", msg);
            }
						
        }
				//================================检查状态尝试重连=====================
				if (!ESP8266_IsConnected())
        {
            // 避免频繁重连
						if ((xTaskGetTickCount() - last_activity_tick) >= pdMS_TO_TICKS(IDLE_TIMEOUT_MS))
            {
                // 跳过本次重连，等待 LowPowerTask 进入休眠
                continue;
            }
						
            if (first_start==1||(xTaskGetTickCount() - last_reconnect_attempt) > pdMS_TO_TICKS(RECONNECT_INTERVAL))
            {
                printf("WiFi 断线，尝试重连...\r\n");
								first_start=0;
                if (ESP8266_Connect_Bemfa())
                {
                    printf("重连成功！\r\n");
                    last_heartbeat = xTaskGetTickCount(); // 重置心跳计时
                }
                else
                {
                    printf("重连失败，稍后重试\r\n");
                }
                last_reconnect_attempt = xTaskGetTickCount();
            }
            continue; // 未连接则跳过心跳
        }
        // 心跳（50 秒间隔）
        if ((xTaskGetTickCount() - last_heartbeat) > pdMS_TO_TICKS(50000))
        {
            if (ESP8266_IsConnected())
            {
                ESP8266_Heartbeat();
                last_heartbeat = xTaskGetTickCount();
            }
        }
    }
}

/**
 * @brief OLED 刷新任务：等待信号量，收到后刷新屏幕
 */
void OLEDUpdateTask(void *pvParameters)
{
    while(1)
    {
        // 无限等待刷新信号
        xSemaphoreTake(xOLEDSemaphore, portMAX_DELAY);
        Menu_Refresh();
    }
}


void LowPowerTask(void *pvParameters) {
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));   // 每秒检查一次
        if (g_manual_sleep_flag ||\
					(xTaskGetTickCount() - last_activity_tick) >= pdMS_TO_TICKS(IDLE_TIMEOUT_MS)) {
            // 进入低功耗
						g_manual_sleep_flag = 0;        // 清除手动休眠标志
            Enter_StopMode();
        }
    }
}

#include "stm32f10x_pwr.h"
#include "stm32f10x_exti.h"

void Enter_StopMode(void) {
    // 1. 挂起所有任务（除自身）
    vTaskSuspendAll();
    OLED_Display_Off();
    // 2. 关闭外设时钟（保留唤醒所需）
    // 例如：关闭 SPI2、USART3、TIM4 等，但保留 EXTI 和 USART3 接收中断
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_SPI2, DISABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART3, DISABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM4, DISABLE);
    // 注意：若使用 RC522 需要其 IRQ 唤醒，则保留相应 GPIO 中断
    
    // 3. 配置唤醒源（以 PA0 外部中断为例）
    EXTI_InitTypeDef EXTI_InitStructure;
    GPIO_InitTypeDef GPIO_InitStructure;
    // 开启 GPIOA 时钟
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    // 配置 PA0 为输入（下降沿唤醒）
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPD;
    GPIO_Init(GPIOA, &GPIO_InitStructure);
    // 连接到 EXTI0
    GPIO_EXTILineConfig(GPIO_PortSourceGPIOA, GPIO_PinSource0);
		EXTI_ClearITPendingBit(EXTI_Line0);
    EXTI_InitStructure.EXTI_Line = EXTI_Line0;
    EXTI_InitStructure.EXTI_Mode = EXTI_Mode_Interrupt;
    EXTI_InitStructure.EXTI_Trigger = EXTI_Trigger_Rising;
    EXTI_InitStructure.EXTI_LineCmd = ENABLE;
    EXTI_Init(&EXTI_InitStructure);
    // 使能 EXTI0 中断
    NVIC_EnableIRQ(EXTI0_IRQn);
    
    // 4. 进入 STOP 模式（低功耗调节器，WFI 等待中断）
    PWR_EnterSTOPMode(PWR_Regulator_LowPower, PWR_STOPEntry_WFI);
    
    // 5. 唤醒后，重新配置系统时钟（HSE/HSI）
    SystemInit();   // 需在 SystemInit 中确保 HSE 启动
    
		NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);   // 与 FreeRTOS 配置匹配
    // 6. 重新初始化所有外设（硬件初始化）
    beep_init();
    usart1_init(115200);
    TIM4_CH1_Init(200, 7200);
    w25q128_init();
    OLED_Init();
    RFID_Init();
//    Lock_Init();
    Finger_Init();
    USART3_Init(115200);
		OLED_Display_On();
    // 7. 恢复任务调度
    xTaskResumeAll();
		// 8. 更新活动时间戳，防止刚唤醒又进入睡眠
    last_activity_tick = xTaskGetTickCount();
		first_start=1;//重连WiFi
    // 重新连接 WiFi（可选，或由任务重连）
//    ESP8266_Connect_Bemfa();
}
void EXTI0_IRQHandler(void) {
    if (EXTI_GetITStatus(EXTI_Line0) != RESET) {
        EXTI_ClearITPendingBit(EXTI_Line0);  // 必须清除，否则会一直触发
        // 这里不需要做任何事，WFE/WFI 醒来后会自动继续执行后面的代码
        // 也可以留空，只要清标志即可
    }
}
