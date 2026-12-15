#ifndef _ESP8266_H_
#define _ESP8266_H_

#include "stm32f10x.h"
#include <stdint.h>

extern uint32_t last_heartbeat;
// ==================== 缓冲区大小 ====================
#define CMD_BUF_SIZE   128
#define RESP_BUF_SIZE  512

// ==================== 连接状态 ====================
typedef enum {
    ESP8266_STATUS_DISCONNECTED = 0,
    ESP8266_STATUS_CONNECTING,
    ESP8266_STATUS_WIFI_OK,
    ESP8266_STATUS_TCP_CONNECTED,
    ESP8266_STATUS_READY
} ESP8266_Status_t;

// ==================== 函数声明 ====================

void USART3_Init(uint32_t baudrate);
void USART3_SendString(char *str);
void USART3_SendRaw(char *str);      // 发送裸数据（不自动加\r\n，用于透传）

uint8_t ESP8266_SendCmdWait(char *cmd, char *expected, uint32_t timeout_ms);
uint8_t ESP8266_Connect_Bemfa(void);          // 连接巴法云（TCP透传）
void ESP8266_Heartbeat(void);                 // 发送心跳
uint8_t ESP8266_IsConnected(void);
uint8_t ESP8266_ProcessMessage(void);         // 解析接收到的数据
char*  ESP8266_GetLastMessage(void);
void ESP8266_Disconnect(void);
ESP8266_Status_t ESP8266_GetStatus(void);

// ==================== 网络与云平台配置 ====================
// 使用前请替换为你自己的 WiFi 与巴法云参数，公开仓库切勿提交真实凭据
#define WIFI_SSID           "YOUR_WIFI_SSID"
#define WIFI_PASSWORD       "YOUR_WIFI_PASSWORD"
#define BEMFA_UID           "YOUR_BEMFA_UID"     // 巴法云私钥，控制台可查
#define BEMFA_TOPIC         "YOUR_TOPIC"         // 巴法云主题名
#endif
