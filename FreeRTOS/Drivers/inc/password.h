#ifndef __PASSWORD_H
#define __PASSWORD_H                 // 防止头文件被重复包含

#include "stm32f10x.h"               // STM32F10x 标准外设库
#include <stdint.h>                  // 标准整数类型（uint8_t, uint32_t 等）
#include <string.h>                  // 字符串操作函数（strlen, strcmp, strncmp）

extern uint8_t g_manual_sleep_flag;
#define OPEN_TIME   5000//密码错误三次锁定时间

// ==================== 密码配置常量 ====================
#define PASSWORD_MAX_LEN       8     // 密码最大长度（8位）
#define PASSWORD_STORAGE_ADDR  0x200000 // 密码在 W25Q128 中的存储地址（系统分区）
#define PASSWORD_DEFAULT       "123456" // 默认密码（未使用，仅作参考）
#define MASTER_PASSWORD  "88888888"   // 万能密码（硬编码，用于管理员操作）
// ==================== 密码验证结果枚举 ====================
typedef enum {
    PWD_OK = 0,          // 密码正确
    PWD_ERROR = 1,       // 密码错误
    PWD_EMPTY = 2,       // 密码为空
    PWD_TOO_LONG = 3,    // 密码太长
    PWD_NOT_SET = 4,     // 密码尚未设置（首次使用）
    PWD_MASTER = 5       // 使用万能密码
} PasswordResult_t;

// ==================== 门锁状态枚举 ====================
typedef enum {
    LOCK_STATE_IDLE,            // 空闲状态（等待开始输入）
    LOCK_STATE_INPUT_PASSWORD,  // 输入密码状态
    LOCK_STATE_VERIFYING,       // 验证密码中（预留）
    LOCK_STATE_UNLOCKED,        // 已开锁状态
    LOCK_STATE_CHANGE_PWD,      // 修改密码状态
    LOCK_STATE_SET_PWD,         // 首次设置密码状态
    LOCK_STATE_WAIT_MASTER,      // 等待输入万能密码（用于修改密码前验证）
		LOCK_STATE_ERROR_LOCKED,     // 错误锁定状态
		LOCK_STATE_FP_ADD,           // 指纹添加模式（空闲态按B进入）
		LOCK_STATE_FP_CHECK,         // 指纹检测模式（空闲态按C进入）
		LOCK_STATE_SLEEP_CONFIRM     // 确认休眠状态
} LockState_t;

// ==================== 门锁控制结构体 ====================
typedef struct {
    LockState_t state;           // 当前状态（状态机）
    char password[9];            // 当前输入的密码缓冲区（8位 + '\0'）
    uint8_t pwd_index;           // 当前已输入的密码位数（0~8）
    uint8_t lock_status;         // 开锁状态（0=锁定，1=已开锁）
    uint32_t unlock_time;        // 开锁时的时间戳（用于超时自动锁定）
    uint8_t retry_count;         // 密码错误次数（超过3次触发锁定）
		uint32_t lock_start_time;    // 锁定开始时间
		uint32_t fp_time;            // 指纹模式进入时间戳（超时退出用）
		uint32_t fp_last_tick;       // 指纹检测轮询上次时间
} DoorLock_t;

// ==================== 密码管理函数声明 ====================
uint8_t Password_IsSet(void);            // 检查密码是否已设置
uint8_t Password_Verify(char *input);    // 验证输入的密码
uint8_t Password_Set(char *new_pwd);     // 设置新密码
uint8_t Password_Change(char *old_pwd, char *new_pwd); // 修改密码
void Password_Clear(void);               // 清除密码（擦除 Flash）
uint8_t Password_CheckMaster(char *input); // 检查是否为万能密码
uint32_t Password_GetAddr(void);         // 获取密码存储地址

// ==================== 门锁控制函数声明 ====================
void Lock_Init(void);                    // 初始化门锁状态机
void Lock_Process_Key(char key);         // 处理按键输入（核心逻辑）
void Lock_Update(void);                  // 状态更新（超时自动锁定）
uint8_t Lock_IsUnlocked(void);           // 获取开锁状态
void Lock_Beep_Short(void);              // 短蜂鸣（按键反馈）
void Lock_Beep_Long(void);               // 长蜂鸣（成功反馈）
void Lock_Beep_Error(void);              // 错误蜂鸣（失败反馈）

void Lock_NFC_Open(void);       // NFC 开门
void Lock_NFC_Fail(void);       // NFC 开门失败

void Lock_Remote_Open(void);		//远程开门

#endif
