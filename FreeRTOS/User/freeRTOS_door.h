#ifndef _FREERTOS_DOOR_H_
#define _FREERTOS_DOOR_H_

#include "stm32f10x.h"
#include "FreeRTOS.h"
#include "queue.h"
#include "semphr.h"


extern volatile uint32_t last_activity_tick;
#define IDLE_TIMEOUT_MS   (60000)   // 60 秒无操作进入低功耗
//#define RECONNECT_INTERVAL   (25000) // 25秒重试间隔，自动重连WiFi

// ---- 全局队列和信号量（供各任务使用） ----
extern QueueHandle_t xKeyQueue;      // 按键事件 (char)
extern QueueHandle_t xCmdQueue;      // 命令事件 (uint8_t: 0x01=NFC开门, 0x02=远程开门)
extern SemaphoreHandle_t xOLEDSemaphore; // 触发 OLED 刷新

// ---- 任务函数声明 ----
void KeyScanTask(void *pvParameters);
void LockStateTask(void *pvParameters);
void NFCPollTask(void *pvParameters);
void ESP8266Task(void *pvParameters);
void OLEDUpdateTask(void *pvParameters);

// ---- 启动 FreeRTOS ----
void freertos_dome(void);

void LowPowerTask(void *pvParameters);//低功耗任务
void Enter_StopMode(void);
#endif
