#include "menu.h"
#include "oled.h"
#include "tim.h"
#include <string.h>
#include <stdio.h>

// ==================== 静态变量 ====================
static MenuData_t s_menu = {
    .state = MENU_IDLE,
    .password_display = {0},
    .pwd_len = 0,
    .retry_count = 0,
    .lock_status = 0,
    .lock_time = 0
};

static char s_temp_message[21] = {0};   // 临时消息缓存
static uint32_t s_msg_time = 0;         // 消息显示时间
static uint8_t s_show_message = 0;      // 是否显示临时消息
static uint8_t s_fp_add_id = 0;          // 指纹添加模式当前选中的ID

// ==================== 私有绘制函数 ====================

/**
  * @brief  绘制状态栏（底部，显示错误次数或状态）
  */
static void _draw_status_bar(uint8_t page) {
		char buf[20];
    if (s_menu.retry_count > 0) {
        sprintf(buf, "Attempts: %d/3", s_menu.retry_count);
        OLED_ShowString_6x8(page, 0, buf, 0);
    } else if (s_menu.state == MENU_INPUT_PASSWORD || s_menu.state == MENU_SET_PASSWORD) {
        // 输入密码或设置密码时，即使0次也显示
        OLED_ShowString_6x8(page, 0, "Attempts: 0/3", 0);
    } else if (s_menu.lock_status) {
        OLED_ShowString_6x8(page, 0, "Press * to lock", 0);
    } else {
        OLED_ShowString_6x8(page, 0, "                ", 0);
    }
}

/**
  * @brief  绘制密码星号行
  */
static void _draw_password_stars(uint8_t page) {
    if (s_menu.pwd_len > 0) {
        char stars[9] = {0};
        for (int i = 0; i < s_menu.pwd_len && i < 8; i++) {
            stars[i] = '*';
        }
        OLED_ShowString_6x8(page, 0, stars, 0);
    } else {
        OLED_ShowString_6x8(page, 0, "          ", 0);
    }
}

/**
  * @brief  绘制标题行（8x16 字体）
  */
static void _draw_title(const char *title) {
    OLED_ShowString_8x16(0, 0, (char *)title, 0);
}

/**
  * @brief  绘制内容行（6x8 字体，自动居中）
  */
static void _draw_content(uint8_t page, const char *content) {
    // 简单居中：计算偏移量
    int len = strlen(content);
    int col = (128 - len * 6) / 2;  // 6x8 字体每字符 6 像素宽
    if (col < 0) col = 0;
    OLED_ShowString_6x8(page, col, (char *)content, 0);
}

// ==================== 各状态界面绘制函数 ====================

/**
  * @brief  绘制空闲界面
  */
static void _draw_idle(void) {
    OLED_Clear();
    _draw_title("  Smart Lock  ");
    _draw_content(3, "Press any key");
    OLED_Update();
}

/**
  * @brief  绘制输入密码界面
  */
static void _draw_input_password(void) {
    OLED_Clear();
    _draw_title("  Smart Lock  ");
    _draw_content(2, "Enter Password");
    _draw_password_stars(4);
    _draw_status_bar(6);
    OLED_Update();
}

/**
  * @brief  绘制设置密码界面
  */
static void _draw_set_password(void) {
    OLED_Clear();
    _draw_title("  Smart Lock  ");
    _draw_content(2, "Set Password");
    _draw_password_stars(4);
    _draw_status_bar(6);
    OLED_Update();
}

/**
  * @brief  绘制已开锁界面
  */
static void _draw_unlocked(void) {
    OLED_Clear();
    _draw_title("   Unlocked   ");
    _draw_content(2, "Door Opened");
    _draw_content(4, "Press * to lock");
	// ---- 从 W25Q128 读取汉字并写入缓冲区 ----
    // 汉字索引：0~6 对应“狗修金欢迎回家”
    // 从页3开始，列偏移8，每个汉字占16列
    uint8_t start_page = 3;
    uint8_t start_column = 8;

    for (uint8_t i = 0; i < 7; i++) {
        OLED_WriteChineseFromW25Q(start_page, start_column + i * 16, i);
    }
    OLED_Update();
}

/**
  * @brief  绘制等待万能密码界面
  */
static void _draw_wait_master(void) {
    OLED_Clear();
    _draw_title("  Smart Lock  ");
    _draw_content(2, "Enter Master");
    _draw_password_stars(4);
    _draw_status_bar(6);
    OLED_Update();
}

/**
  * @brief  绘制修改密码界面
  */
static void _draw_change_password(void) {
    OLED_Clear();
    _draw_title("  Smart Lock  ");
    _draw_content(2, "New Password");
    _draw_password_stars(4);
    _draw_status_bar(6);
    OLED_Update();
}

/**
  * @brief  绘制错误锁定界面
  */
static void _draw_error_locked(void) {
    OLED_Clear();
    _draw_title("  Smart Lock  ");
    _draw_content(2, "Too many errors");
    _draw_content(3, "Locked for 5s");
    OLED_Update();
}

/**
  * @brief  绘制关于界面（预留）
  */
static void _draw_about(void) {
    OLED_Clear();
    _draw_title("  About  ");
    _draw_content(2, "Smart Lock v1.0");
    _draw_content(4, "By YourName");
    OLED_Update();
}
// ==================== NFC 界面 ====================

/**
  * @brief  绘制等待刷卡界面
  */
static void _draw_nfc_waiting(void) {
    OLED_Clear();
    _draw_title("  Smart Lock  ");
    _draw_content(2, "Please swipe");
    _draw_content(3, "your NFC card");
    // 底部显示一个小图标提示（可选）
    OLED_ShowString_6x8(6, 40, "[NFC READY]", 0);
    OLED_Update();
}

/**
  * @brief  绘制刷卡验证中界面
  */
static void _draw_nfc_verifying(void) {
    OLED_Clear();
    _draw_title("  Smart Lock  ");
    _draw_content(2, "Reading Card...");
    // 动态等待动画：简单显示三个点（可由外部控制）
    OLED_ShowString_6x8(4, 50, "Please wait", 0);
    OLED_Update();
}

/**
  * @brief  绘制刷卡成功界面
  */
static void _draw_nfc_success(void) {
    OLED_Clear();
    _draw_title("   Unlocked   ");
    _draw_content(2, " Card Verified");
    _draw_content(3, "  Door Opened");
    // 显示一个对勾或笑脸（这里用字符串表示）
    OLED_ShowString_6x8(5, 50, "Access OK", 0);
    OLED_Update();
}

/**
  * @brief  绘制刷卡失败界面（非法卡）
  */
static void _draw_nfc_fail(void) {
    OLED_Clear();
    _draw_title("  Smart Lock  ");
    _draw_content(2, " Card Denied");
    _draw_content(3, "   Stranger");
    _draw_content(5, "Try again");
    OLED_Update();
}

// ==================== 指纹界面 ====================

/**
  * @brief  绘制指纹验证界面
  */
static void _draw_fingerprint(void) {
    OLED_Clear();
    _draw_title("  Smart Lock  ");
    _draw_content(2, "Place Finger");
    _draw_content(3, "   on Sensor");
    OLED_Update();
}

/**
  * @brief  绘制指纹添加界面
  */
static void _draw_fp_add(void) {
    char buf[24];
    OLED_Clear();
    _draw_title("Add Fingerprint");
    sprintf(buf, "ID: %d", s_fp_add_id);
    _draw_content(2, buf);
    _draw_content(3, "A/D:ID  #:Save");
    _draw_content(4, "*:Back");
    OLED_Update();
}
// ==================== 手动休眠界面 ====================
static void _draw_sleep_confirm(void) {
    OLED_Clear();
    _draw_title("  Sleep Mode  ");
    _draw_content(2, "Press # to sleep");
    _draw_content(3, "Press * to cancel");
    OLED_Update();
}
// ==================== 公共函数 ====================

/**
  * @brief  菜单系统初始化
  */
void Menu_Init(uint8_t is_password_set) {
    // 清空临时消息
    s_show_message = 0;
    s_temp_message[0] = '\0';
    s_msg_time = 0;

    // 根据密码是否设置，决定初始状态
    if (is_password_set) {
        s_menu.state = MENU_INPUT_PASSWORD;
    } else {
        s_menu.state = MENU_SET_PASSWORD;
    }
    s_menu.pwd_len = 0;
    s_menu.retry_count = 0;
    s_menu.lock_status = 0;
    memset(s_menu.password_display, 0, 9);

    Menu_Refresh();
}

/**
  * @brief  更新菜单状态
  */
void Menu_SetState(MenuState_t new_state) {
    s_menu.state = new_state;
    // 切换界面时清除临时消息，确保新界面立即绘制
    s_show_message = 0;
    s_temp_message[0] = '\0';
    Menu_Refresh();
}

/**
  * @brief  设置指纹添加模式当前ID并重绘
  */
void Menu_SetFPID(uint8_t id) {
    s_fp_add_id = id;
    Menu_Refresh();
}

/**
  * @brief  更新密码显示
  */
void Menu_UpdatePassword(const char *pwd, uint8_t len) {
    s_menu.pwd_len = len;
    // 生成星号显示
    for (int i = 0; i < len && i < 8; i++) {
        s_menu.password_display[i] = '*';
    }
    if (len < 8) {
        s_menu.password_display[len] = '\0';
    }
    Menu_Refresh();
}

/**
  * @brief  更新错误次数显示
  */
void Menu_UpdateRetryCount(uint8_t count) {
		s_menu.retry_count = count;
    // 强制清除临时消息，确保界面立即刷新
    s_show_message = 0;
    s_temp_message[0] = '\0';
    Menu_Refresh();
}

/**
  * @brief  更新开锁状态显示
  */
void Menu_UpdateLockStatus(uint8_t status, uint32_t time) {
    s_menu.lock_status = status;
    s_menu.lock_time = time;
    Menu_Refresh();
}

/**
  * @brief  显示临时提示消息
  */
void Menu_ShowMessage(const char *msg) {
    if (!msg) return;
    strncpy(s_temp_message, msg, 20);
    s_temp_message[20] = '\0';
    s_show_message = 1;
    s_msg_time = GetTick();

    // 立即显示消息
    OLED_Clear();
    _draw_title("  Message  ");
    _draw_content(3, s_temp_message);
    OLED_Update();
}

/**
  * @brief  刷新屏幕
  */
void Menu_Refresh(void) {
    // 如果正在显示临时消息，检查是否超时
    if (s_show_message) {
        if (GetTick() - s_msg_time > 2000) {
            s_show_message = 0;
            s_temp_message[0] = '\0';
        } else {
            // 继续显示消息，不刷新菜单
            return;
        }
    }

    // 根据当前状态绘制对应界面
    switch (s_menu.state) {
        case MENU_IDLE:
            _draw_idle();
            break;
        case MENU_INPUT_PASSWORD:
            _draw_input_password();
            break;
        case MENU_SET_PASSWORD:
            _draw_set_password();
            break;
        case MENU_UNLOCKED:
            _draw_unlocked();
            break;
        case MENU_WAIT_MASTER:
            _draw_wait_master();
            break;
        case MENU_CHANGE_PASSWORD:
            _draw_change_password();
            break;
        case MENU_ERROR_LOCKED:
            _draw_error_locked();
            break;
        case MENU_ABOUT:
            _draw_about();
            break;
        // ====== NFC 状态 ======
        case MENU_NFC_WAITING:
            _draw_nfc_waiting();
            break;
        case MENU_NFC_VERIFYING:
            _draw_nfc_verifying();
            break;
        case MENU_NFC_SUCCESS:
            _draw_nfc_success();
            break;
        case MENU_NFC_FAIL:
            _draw_nfc_fail();
            break;
        // ====== 指纹状态 ======
        case MENU_FINGERPRINT:
            _draw_fingerprint();
            break;
        // ====== 指纹模式 ======
        case MENU_FP_ADD:
            _draw_fp_add();
            break;
        case MENU_FP_CHECK:
            _draw_fingerprint();
            break;
				case MENU_SLEEP_CONFIRM:
						_draw_sleep_confirm();
						break;
        default:
            break;
    }
}

/**
  * @brief  获取当前菜单状态
  */
MenuState_t Menu_GetState(void) {
    return s_menu.state;
}
