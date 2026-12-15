#include "esp8266.h"
#include "tim.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "FreeRTOS.h"
#include "task.h"


// ==================== 缓冲区 ====================
char cmd_buf[CMD_BUF_SIZE];
char resp_buf[RESP_BUF_SIZE];
static uint16_t resp_index = 0;

// ==================== 状态变量 ====================
static ESP8266_Status_t esp8266_status = ESP8266_STATUS_DISCONNECTED;
uint32_t last_heartbeat;

// ==================== 私有函数 ====================
static void ESP8266_ClearRespBuf(void);
//static void ESP8266_SendDataToBemfa(char *data);  // 发送数据到巴法云（透传）

// ==================== USART3 初始化 ====================
void USART3_Init(uint32_t baudrate) {
    GPIO_InitTypeDef GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART3, ENABLE);

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_11;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    USART_InitStructure.USART_BaudRate = baudrate;
    USART_InitStructure.USART_WordLength = USART_WordLength_8b;
    USART_InitStructure.USART_StopBits = USART_StopBits_1;
    USART_InitStructure.USART_Parity = USART_Parity_No;
    USART_InitStructure.USART_Mode = USART_Mode_Tx | USART_Mode_Rx;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_Init(USART3, &USART_InitStructure);

    NVIC_InitStructure.NVIC_IRQChannel = USART3_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);
    USART_ITConfig(USART3, USART_IT_RXNE, ENABLE);

    USART_Cmd(USART3, ENABLE);

    ESP8266_ClearRespBuf();
    esp8266_status = ESP8266_STATUS_DISCONNECTED;
    last_heartbeat = 0;
}

// ==================== 发送字符串 ====================
void USART3_SendString(char *str) {
    while (*str) {
        while (USART_GetFlagStatus(USART3, USART_FLAG_TXE) == RESET);
        USART_SendData(USART3, *str++);
    }
}

// ==================== 发送裸数据（不加\r\n，用于透传） ====================
void USART3_SendRaw(char *str) {
    USART3_SendString(str);
}

// ==================== 清空缓冲区 ====================
static void ESP8266_ClearRespBuf(void) {
    memset(resp_buf, 0, RESP_BUF_SIZE);//内存初始化函数,将指定内存区域前n个字节设置特定值
    resp_index = 0;
}

// ==================== 发送 AT 指令并等待响应 ====================
uint8_t ESP8266_SendCmdWait(char *cmd, char *expected, uint32_t timeout_ms) {
    uint32_t start = GetTick();
    ESP8266_ClearRespBuf();
    USART3_SendString(cmd);
    USART3_SendString("\r\n");

    while ((GetTick() - start) < timeout_ms) {
        if (strstr(resp_buf, expected) != NULL) {
            return 1;
        }
        Delay_Ms(10);
    }
    return 0;
}

// ==================== 进入透传模式 ====================
static uint8_t ESP8266_EnterTransparentMode(void) {
    // 发送 AT+CIPMODE=1 进入透传模式
    if (!ESP8266_SendCmdWait("AT+CIPMODE=1", "OK", 2000)) {
        printf("设置透传模式失败\r\n");
        return 0;
    }
    // 发送 AT+CIPSEND 进入透传
    USART3_SendString("AT+CIPSEND\r\n");
    Delay_Ms(500);
    // 等待 '>' 提示符
    uint32_t start = GetTick();
    while ((GetTick() - start) < 3000) {
        if (strstr(resp_buf, ">") != NULL) {
            printf("已进入透传模式\r\n");
            return 1;
        }
        Delay_Ms(50);
    }
    printf("进入透传模式超时\r\n");
    return 0;
}

// ==================== 连接巴法云（TCP 透传） ====================
uint8_t ESP8266_Connect_Bemfa(void) {
    esp8266_status = ESP8266_STATUS_CONNECTING;
		USART3_SendString("+++");
    Delay_Ms(300); 
    // 1. 复位模块
    USART3_SendString("AT+RST\r\n");
    Delay_Ms(3000);
    ESP8266_ClearRespBuf();

    // 2. 测试 AT
    if (!ESP8266_SendCmdWait("AT", "OK", 2000)) {
        printf("ESP8266 无响应！\r\n");
        esp8266_status = ESP8266_STATUS_DISCONNECTED;
        return 0;
    }
    printf("ESP8266 AT 正常\r\n");

    // 3. 设置 WiFi 模式为 Station
    if (!ESP8266_SendCmdWait("AT+CWMODE=1", "OK", 1000)) {
        printf("设置 WiFi 模式失败\r\n");
        return 0;
    }

    // 4. 连接 WiFi
    sprintf(cmd_buf, "AT+CWJAP=\"%s\",\"%s\"", WIFI_SSID, WIFI_PASSWORD);
    printf("正在连接 WiFi: %s...\r\n", WIFI_SSID);
    if (!ESP8266_SendCmdWait(cmd_buf, "OK", 10000)) {
        printf("WiFi 连接失败！\r\n");
        esp8266_status = ESP8266_STATUS_DISCONNECTED;
        return 0;
    }
    printf("WiFi 连接成功！\r\n");
    esp8266_status = ESP8266_STATUS_WIFI_OK;

    // 5. 建立 TCP 连接到巴法云 8344 端口
    if (!ESP8266_SendCmdWait("AT+CIPSTART=\"TCP\",\"bemfa.com\",8344", "CONNECT", 8000)) {
        printf("TCP 连接失败！\r\n");
        return 0;
    }
    printf("TCP 连接成功！\r\n");
    esp8266_status = ESP8266_STATUS_TCP_CONNECTED;

    // 6. 进入透传模式
    if (!ESP8266_EnterTransparentMode()) {
        printf("进入透传模式失败\r\n");
        return 0;
    }

    // 7. 发送订阅命令（透传模式下直接发送）
    sprintf(cmd_buf, "cmd=1&uid=%s&topic=%s\r\n", BEMFA_UID, BEMFA_TOPIC);
    USART3_SendRaw(cmd_buf);
    // 等待订阅响应，可能需要几秒
    Delay_Ms(2000);
    // 检查是否有响应（可选）

    esp8266_status = ESP8266_STATUS_READY;
    last_heartbeat = GetTick();
    printf("巴法云 TCP 透传连接完成！\r\n");
    return 1;
}

// ==================== 发送心跳 ====================
void ESP8266_Heartbeat(void) {
    if (esp8266_status == ESP8266_STATUS_READY) {
        USART3_SendRaw("cmd=0&msg=ping\r\n");
        last_heartbeat = GetTick();
        // 可选：清空响应，避免干扰
        // ESP8266_ClearRespBuf();
    }
}

// ==================== 检查是否连接 ====================
uint8_t ESP8266_IsConnected(void) {
    return (esp8266_status == ESP8266_STATUS_READY);
}

// ==================== 获取状态 ====================
ESP8266_Status_t ESP8266_GetStatus(void) {
    return esp8266_status;
}

// ==================== 处理接收到的消息（透传模式） ====================
uint8_t ESP8266_ProcessMessage(void) {
    if (resp_index == 0) return 0;   // 空缓冲区
    char *buf = resp_buf;
    uint16_t len = resp_index;
    char *msg_start = NULL;
    uint16_t msg_len = 0;
    uint16_t consume_pos = 0;  //记录本次消费到缓冲区哪个位置

    // 1. URL格式 msg=xxx
    for (uint16_t i = 0; i < len - 3; i++) {
        if (buf[i] == 'm' && buf[i+1] == 's' && buf[i+2] == 'g' && buf[i+3] == '=') {
            msg_start = &buf[i+4];
            consume_pos = i; //这条消息整体起始偏移
            // 找结束符 & \r \n
            for (uint16_t j = i+4; j < len; j++) {
                if (buf[j] == '&' || buf[j] == '\r' || buf[j] == '\n') {
                    msg_len = j - (i+4);
                    // 消费到j+1位置，跳过这个分隔符
                    consume_pos = j + 1;
                    break;
                }
            }
            if (msg_len == 0) {
                //没找到分隔符，数据到缓冲区末尾，暂时不消费，等后续数据，直接return0
                return 0;
            }
            break;
        }
    }

    // 2. JSON格式解析
    if (msg_start == NULL) {
        for (uint16_t i = 0; i < len - 5; i++) {
            if (buf[i] == '"' && buf[i+1] == 'm' && buf[i+2] == 's' && buf[i+3] == 'g' &&
                buf[i+4] == '"' && buf[i+5] == ':' && buf[i+6] == '"') {
                msg_start = &buf[i+7];
                consume_pos = i;
                for (uint16_t j = i+7; j < len; j++) {
                    if (buf[j] == '"') {
                        msg_len = j - (i+7);
                        consume_pos = j + 1;
                        break;
                    }
                }
                if(msg_len == 0){
                    return 0;
                }
                break;
            }
        }
    }

    if (msg_start != NULL && msg_len > 0) {
        uint16_t copy_len = msg_len;
        if (copy_len > CMD_BUF_SIZE - 1) copy_len = CMD_BUF_SIZE - 1;
        memcpy(cmd_buf, msg_start, copy_len);
        cmd_buf[copy_len] = '\0';
        //只移除已经消费掉的数据，剩余数据向前拷贝保留，不全部清空！
        uint16_t remain = resp_index - consume_pos;
        memmove(resp_buf, resp_buf + consume_pos, remain);
        resp_index = remain;

        return 1;
    }
    return 0;
}

// ==================== 获取最后一条消息 ====================
char* ESP8266_GetLastMessage(void) {
    return cmd_buf;
}

// ==================== 断开连接 ====================
void ESP8266_Disconnect(void) {
    // 退出透传模式：发送 +++
    USART3_SendRaw("+++");
    Delay_Ms(500);
    USART3_SendString("AT+CIPCLOSE\r\n");
    Delay_Ms(500);
    esp8266_status = ESP8266_STATUS_WIFI_OK;
}

// ==================== USART3 中断服务函数 ====================
void USART3_IRQHandler(void) {
    if (USART_GetITStatus(USART3, USART_IT_RXNE) != RESET) {
        uint8_t data = USART_ReceiveData(USART3);
        // 存入缓冲区
        if (resp_index < RESP_BUF_SIZE - 1) {
            resp_buf[resp_index++] = data;
        }
        // 转发到 USART1 用于调试
        while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET);
        USART_SendData(USART1, data);
        USART_ClearITPendingBit(USART3, USART_IT_RXNE);
    }
}
