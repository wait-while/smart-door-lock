#ifndef __MENU_H
#define __MENU_H

#include <stdint.h>

// ==================== 菜单状态枚举 ====================
typedef enum {
    MENU_IDLE,              // 空闲状态（等待按键唤醒）
    MENU_INPUT_PASSWORD,    // 输入密码
    MENU_SET_PASSWORD,      // 首次设置密码
    MENU_UNLOCKED,          // 已开锁
    MENU_WAIT_MASTER,       // 等待输入万能密码
    MENU_CHANGE_PASSWORD,   // 修改密码
    MENU_ERROR_LOCKED,      // 错误次数过多，锁定中
    MENU_ABOUT       ,      // 关于/系统信息（预留）
		// ======  NFC 状态 ======
    MENU_NFC_WAITING,       // 等待刷卡（空闲时显示）
    MENU_NFC_VERIFYING,     // 刷卡验证中
    MENU_NFC_SUCCESS,       // 刷卡成功，门已开
    MENU_NFC_FAIL,          // 刷卡失败（非法卡）
		// ====== 指纹状态 ======
    MENU_FINGERPRINT,       // 指纹验证
		// ====== 指纹模式 ======
    MENU_FP_ADD,            // 指纹添加（空闲态按B进入）
    MENU_FP_CHECK,          // 指纹检测（空闲态按C进入）
		// ====== 指纹模式 ======
		MENU_SLEEP_CONFIRM              // 休眠确认界面
} MenuState_t;

// ==================== 菜单数据结构 ====================
typedef struct {
    MenuState_t state;          // 当前菜单状态
    char password_display[9];   // 密码星号显示（如 "****"）
    uint8_t pwd_len;            // 当前密码长度
    uint8_t retry_count;        // 错误次数
    uint8_t lock_status;        // 开锁状态（0=锁定，1=开锁）
    uint32_t lock_time;         // 开锁时间戳（用于超时提示）
} MenuData_t;

// ==================== 函数声明 ====================

/**
  * @brief  菜单系统初始化
  * @param  is_password_set  密码是否已设置（true=已设置，false=首次使用）
  */
void Menu_Init(uint8_t is_password_set);

/**
  * @brief  更新菜单状态（由外部调用，当门锁状态变化时）
  * @param  new_state  新的菜单状态
  */
void Menu_SetState(MenuState_t new_state);

/**
  * @brief  更新密码显示（输入密码时调用）
  * @param  pwd  当前输入的密码字符串（用于生成星号）
  * @param  len  密码长度
  */
void Menu_UpdatePassword(const char *pwd, uint8_t len);

/**
  * @brief  更新错误次数显示
  * @param  count  当前错误次数
  */
void Menu_UpdateRetryCount(uint8_t count);

/**
  * @brief  更新开锁状态显示
  * @param  status  开锁状态（1=开锁，0=锁定）
  * @param  time    开锁时间戳（用于显示剩余时间）
  */
void Menu_UpdateLockStatus(uint8_t status, uint32_t time);

/**
  * @brief  显示提示信息（临时弹窗，2秒后自动恢复）
  * @param  msg  提示信息
  */
void Menu_ShowMessage(const char *msg);
void Menu_SetFPID(uint8_t id);   // 设置指纹添加模式当前ID并重绘

/**
  * @brief  刷新屏幕（将当前菜单绘制到 OLED）
  */
void Menu_Refresh(void);

/**
  * @brief  获取当前菜单状态
  */
MenuState_t Menu_GetState(void);

#endif
