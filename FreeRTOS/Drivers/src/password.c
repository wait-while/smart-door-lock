#include "password.h"          // 对应的头文件
#include "w25q128.h"           // W25Q128 Flash 驱动（读写擦除）
#include "tim.h"               // 定时器延时函数（仅用于初始化阶段）
#include "beep.h"              // 蜂鸣器控制（BEEP_OPEN / BEEP_CLOSE）
#include "string.h"            // 字符串操作
#include "stdio.h"             // printf 打印（串口调试）
#include "oled.h"              // OLED 显示头文件
#include "oledfont.h"          // 用到 F6x8
#include "menu.h"              // 菜单显示头文件
#include "finger.h"            // 指纹模块（Finger_Check / Finger_Add）

/* ========== 新增 FreeRTOS 头文件 ========== */
#include "FreeRTOS.h"
#include "task.h"              // 用于 vTaskDelay()

// 外部声明舵机控制函数（在 main.c 或 pwm.c 中实现）
extern void sg92r_turn_angle(uint8_t angle);


// ========== 指纹相关变量 ==========
static u8 fp_add_id = 0;                // 指纹添加模式当前选中的ID（0~99）
static uint8_t fp_add_requested = 0;    // 1 表示正在请求添加指纹（按 B 后等待万能密码）
uint8_t g_manual_sleep_flag = 0;    // 1 表示请求手动进入低功耗

// ========== 门锁全局变量 ==========
// 静态变量，仅在当前文件可见，存储门锁状态
static DoorLock_t door_lock = {
    .state = LOCK_STATE_IDLE,       // 初始状态：空闲
    .password = {0},                // 密码缓冲区全零
    .pwd_index = 0,                 // 当前输入位数为 0
    .lock_status = 0,               // 默认锁定
    .unlock_time = 0,               // 开锁时间戳为 0
    .retry_count = 0                // 错误次数归零
};


// ========== 密码管理函数 ==========

/**
  * @brief  检查密码是否已经设置
  * @retval 1=已设置，0=未设置
  */
uint8_t Password_IsSet(void) {
    char buffer[PASSWORD_MAX_LEN + 1] = {0};
    int ret;
    
    ret = w25q128_read(buffer, PASSWORD_MAX_LEN, PASSWORD_STORAGE_ADDR);
    if(ret <= 0) {
        return 0;
    }
    
    uint8_t is_empty = 1;
    for(int i = 0; i < ret && i < PASSWORD_MAX_LEN; i++) {
        if(buffer[i] != 0xFF && buffer[i] != 0x00) {
            is_empty = 0;
            break;
        }
    }
    return !is_empty;
}

/**
  * @brief  验证输入的密码
  */
uint8_t Password_Verify(char *input) {
    char stored[PASSWORD_MAX_LEN + 1] = {0};
    int ret;
    
    if(input == NULL || strlen(input) == 0) {
        Menu_ShowMessage("Password Empty");
        return PWD_EMPTY;
    }
    if(strlen(input) > PASSWORD_MAX_LEN) {
        Menu_ShowMessage("Too Long");
        return PWD_TOO_LONG;
    }
    
    // 检查万能密码
    if(strcmp(input, MASTER_PASSWORD) == 0) {
        Menu_ShowMessage("Master Key!");
        return PWD_MASTER;
    }
    
    ret = w25q128_read(stored, PASSWORD_MAX_LEN, PASSWORD_STORAGE_ADDR);
    if(ret <= 0) {
        return PWD_NOT_SET;
    }
    if(strcmp(input, stored) == 0) {
        return PWD_OK;
    }
    return PWD_ERROR;
}

/**
  * @brief  检查输入的密码是否为万能密码
  */
uint8_t Password_CheckMaster(char *input) {
    if(input == NULL) return 0;
    return (strcmp(input, MASTER_PASSWORD) == 0) ? 1 : 0;
}

/**
  * @brief  设置新密码
  */
uint8_t Password_Set(char *new_pwd) {
    int ret;
    if(new_pwd == NULL || strlen(new_pwd) == 0) {
        Menu_ShowMessage("Pwd Empty");
        return PWD_EMPTY;
    }
    if(strlen(new_pwd) > PASSWORD_MAX_LEN) {
        Menu_ShowMessage("Too Long");
        return PWD_TOO_LONG;
    }
    Menu_ShowMessage("Saving...");
    sector_erase(PASSWORD_STORAGE_ADDR);
    ret = w25q128_write_page(new_pwd, strlen(new_pwd), PASSWORD_STORAGE_ADDR);
    char a = 0;
    w25q128_write_page(&a, 1, PASSWORD_STORAGE_ADDR + strlen(new_pwd));
    if(ret > 0) {
        Menu_ShowMessage("Saved OK");
        return PWD_OK;
    } else {
        Menu_ShowMessage("Save Failed");
        return PWD_ERROR;
    }
}

/**
  * @brief  修改密码（需要验证旧密码）
  */
uint8_t Password_Change(char *old_pwd, char *new_pwd) {
    uint8_t verify_result = Password_Verify(old_pwd);
    if(verify_result != PWD_OK && verify_result != PWD_MASTER) {
        Menu_ShowMessage("Old Pwd Error");
        return verify_result;
    }
    return Password_Set(new_pwd);
}

/**
  * @brief  清除密码
  */
void Password_Clear(void) {
    sector_erase(PASSWORD_STORAGE_ADDR);
    Menu_ShowMessage("Cleared");
}

/**
  * @brief  获取密码存储地址
  */
uint32_t Password_GetAddr(void) {
    return PASSWORD_STORAGE_ADDR;
}


// ========== 蜂鸣器辅助函数（在任务中调用，使用 vTaskDelay） ==========

void Lock_Beep_Short(void) {
    BEEP_OPEN();
    vTaskDelay(pdMS_TO_TICKS(50));
    BEEP_OFF();
}

void Lock_Beep_Long(void) {
    BEEP_OPEN();
    vTaskDelay(pdMS_TO_TICKS(200));
    BEEP_OFF();
}

void Lock_Beep_Error(void) {
    for(int i = 0; i < 3; i++) {
        BEEP_OPEN();
        vTaskDelay(pdMS_TO_TICKS(50));
        BEEP_CLOSE();
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}


// ========== 门锁初始化 ==========

void Lock_Init(void) {
    door_lock.state = LOCK_STATE_IDLE;
    door_lock.pwd_index = 0;
    door_lock.lock_status = 0;
    door_lock.retry_count = 0;
    memset(door_lock.password, 0, 9);
    
    if(!Password_IsSet()) {
        door_lock.state = LOCK_STATE_SET_PWD;
        Menu_Init(0);
    } else {
        door_lock.state = LOCK_STATE_INPUT_PASSWORD;
        Menu_Init(1);
    }
}


// ========== 按键处理函数（核心状态机） ==========

/**
  * @brief  指纹入口处理（B=添加（需万能密码），C=检测（无需密码））
  * @retval 1=已处理，0=未处理
  */
static uint8_t Lock_FP_TryEnter(char key) {
    if(key == 'B') {
        // 进入等待万能密码状态
        fp_add_requested = 1;           // 标记请求添加指纹
        door_lock.pwd_index = 0;
        memset(door_lock.password, 0, 9);
        Menu_UpdatePassword(door_lock.password, 0);
        door_lock.state = LOCK_STATE_WAIT_MASTER;
        Menu_SetState(MENU_WAIT_MASTER);
        return 1;
    }
    if(key == 'C') {
        // 直接进入指纹检测
        door_lock.state = LOCK_STATE_FP_CHECK;
        door_lock.fp_time = GetTick();
        door_lock.fp_last_tick = GetTick();
        Menu_SetState(MENU_FP_CHECK);
        return 1;
    }
    return 0;
}

/**
  * @brief  处理按键输入（状态机核心逻辑）
  */
void Lock_Process_Key(char key) {
    if (door_lock.state == LOCK_STATE_ERROR_LOCKED) {
        Menu_ShowMessage("Locked");
        return;
    }
    Lock_Beep_Short();   // 按键反馈
    
    switch(door_lock.state) {
        // ---------- 空闲状态 ----------
        case LOCK_STATE_IDLE:
						if (key == 'D') {
								// 进入休眠确认状态
								door_lock.state = LOCK_STATE_SLEEP_CONFIRM;
								door_lock.pwd_index = 0;
								memset(door_lock.password, 0, 9);
								Menu_SetState(MENU_SLEEP_CONFIRM);
								break;
						}
            if(Lock_FP_TryEnter(key)) break;   // B/C 处理
            // 其他按键进入密码输入
            door_lock.state = LOCK_STATE_INPUT_PASSWORD;
            door_lock.pwd_index = 0;
            memset(door_lock.password, 0, 9);
            Menu_SetState(MENU_INPUT_PASSWORD);
            break;
            
        // ---------- 设置密码 / 输入密码 ----------
        case LOCK_STATE_SET_PWD:
        case LOCK_STATE_INPUT_PASSWORD:
            if(door_lock.state == LOCK_STATE_INPUT_PASSWORD) {
                if(Lock_FP_TryEnter(key)) break;   // B/C 处理
            }
            
            if(key == '#') {
                if(door_lock.pwd_index < 4) {
                    Menu_ShowMessage("Min 4 digits");
                    Lock_Beep_Error();
                    break;
                }
                
                if(door_lock.state == LOCK_STATE_SET_PWD) {
                    if(Password_Set(door_lock.password) == PWD_OK) {
                        Menu_ShowMessage("Password Set!");
                        Lock_Beep_Long();
                        door_lock.state = LOCK_STATE_IDLE;
                        Menu_SetState(MENU_IDLE);
                    } else {
                        Menu_ShowMessage("Set Failed");
                        Lock_Beep_Error();
                    }
                } else {
                    uint8_t result = Password_Verify(door_lock.password);
                    if(result == PWD_OK || result == PWD_MASTER) {
                        Menu_ShowMessage("Unlocked!");
                        Lock_Beep_Long();
                        door_lock.lock_status = 1;
                        sg92r_turn_angle(90);
                        door_lock.unlock_time = GetTick();
                        door_lock.state = LOCK_STATE_UNLOCKED;
                        door_lock.retry_count = 0;
                        Menu_UpdateRetryCount(0);
                        Menu_SetState(MENU_UNLOCKED);
                        Menu_UpdateLockStatus(1, door_lock.unlock_time);
                    } else {
                        door_lock.retry_count++;
                        Menu_UpdateRetryCount(door_lock.retry_count);
                        Lock_Beep_Error();
                        if(door_lock.retry_count >= 3) {
                            Menu_ShowMessage("Locked 5 s");
                            door_lock.state = LOCK_STATE_ERROR_LOCKED;
                            door_lock.lock_start_time = GetTick();
                            door_lock.retry_count = 0;
                            Menu_SetState(MENU_ERROR_LOCKED);
                            door_lock.pwd_index = 0;
                            memset(door_lock.password, 0, 9);
                            Menu_UpdatePassword(door_lock.password, 0);
                        }
                    }
                }
                door_lock.pwd_index = 0;
                memset(door_lock.password, 0, 9);
                Menu_UpdatePassword(door_lock.password, 0);
            }
            else if(key == '*') {
                door_lock.pwd_index = 0;
                memset(door_lock.password, 0, 9);
                Menu_UpdatePassword(door_lock.password, 0);
            }
            else if(key >= '0' && key <= '9') {
                if(door_lock.pwd_index < 8) {
                    door_lock.password[door_lock.pwd_index++] = key;
                    Menu_UpdatePassword(door_lock.password, door_lock.pwd_index);
                } else {
                    Menu_ShowMessage("Max 8 digits");
                    Lock_Beep_Error();
                }
            }
            break;
            
        // ---------- 已开锁状态 ----------
        case LOCK_STATE_UNLOCKED:
            if(key == '#') {
                // 进入修改密码流程（也需要万能密码）
                fp_add_requested = 0;   // 清除可能的添加指纹标记
                door_lock.state = LOCK_STATE_WAIT_MASTER;
                door_lock.pwd_index = 0;
                memset(door_lock.password, 0, 9);
                Menu_SetState(MENU_WAIT_MASTER);
                Menu_UpdatePassword(door_lock.password, 0);
            } 
            else if(key == '*') {
                door_lock.lock_status = 0;
                door_lock.state = LOCK_STATE_IDLE;
                sg92r_turn_angle(0);
                Menu_SetState(MENU_IDLE);
                Menu_UpdateLockStatus(0, 0);
            }
            break;
            
        // ---------- 等待万能密码 ----------
        case LOCK_STATE_WAIT_MASTER:
            if(key == '#') {
                if(door_lock.pwd_index < 4) {
                    Menu_ShowMessage("Min 4 digits");
                    Lock_Beep_Error();
                    break;
                }
                if(Password_CheckMaster(door_lock.password)) {
                    Menu_ShowMessage("Master OK!");
                    if (fp_add_requested) {
                        // ---- 进入指纹添加模式 ----
                        fp_add_requested = 0;
                        fp_add_id = 0;                  // 重置 ID
                        door_lock.state = LOCK_STATE_FP_ADD;
                        door_lock.fp_time = GetTick();
                        Menu_SetState(MENU_FP_ADD);
                        Menu_SetFPID(fp_add_id);        // 显示当前 ID
                    } else {
                        // ---- 进入修改密码模式 ----
												
                        door_lock.state = LOCK_STATE_CHANGE_PWD;
                        Menu_SetState(MENU_CHANGE_PASSWORD);
                    }
                } else {
                    // 验证失败，回到开锁状态（或者原状态）
										// 失败：只清空输入，显示错误，保持 WAIT_MASTER 状态
										Menu_ShowMessage("Master Error");
										Lock_Beep_Error();
										// 不改变 door_lock.state，继续停留在 WAIT_MASTER
                }
                door_lock.pwd_index = 0;
                memset(door_lock.password, 0, 9);
                Menu_UpdatePassword(door_lock.password, 0);
            }
            else if(key == '*') {
                // 取消操作：根据来源返回不同状态
                if (fp_add_requested) {
                    // 来自按 B 添加指纹请求，回到空闲
                    fp_add_requested = 0;
                    door_lock.state = LOCK_STATE_IDLE;
                    Menu_SetState(MENU_IDLE);
                } else {
                    // 来自开锁状态按 # 修改密码，回到开锁
                    door_lock.state = LOCK_STATE_UNLOCKED;
                    Menu_SetState(MENU_UNLOCKED);
                }
                door_lock.pwd_index = 0;
                memset(door_lock.password, 0, 9);
                Menu_UpdatePassword(door_lock.password, 0);
            }
            else if(key >= '0' && key <= '9') {
                if(door_lock.pwd_index < 8) {
                    door_lock.password[door_lock.pwd_index++] = key;
                    Menu_UpdatePassword(door_lock.password, door_lock.pwd_index);
                } else {
                    Menu_ShowMessage("Max 8 digits");
                    Lock_Beep_Error();
                }
            }
            break;
            
        // ---------- 指纹添加模式 ----------
        case LOCK_STATE_FP_ADD:
            if(key == 'A') {
                fp_add_id = (fp_add_id >= 99) ? 0 : fp_add_id + 1;
                Menu_SetFPID(fp_add_id);
            } else if(key == 'D') {
                fp_add_id = (fp_add_id == 0) ? 99 : fp_add_id - 1;
                Menu_SetFPID(fp_add_id);
            } else if(key == '#' || key == 'B') {
                if(Finger_Add(fp_add_id)) {
                    Menu_ShowMessage("FP Add OK");
                    Lock_Beep_Long();
                } else {
                    Menu_ShowMessage("FP Add Fail");
                    Lock_Beep_Error();
                }
                fp_add_requested = 0;   // 清除标记
                door_lock.state = LOCK_STATE_IDLE;
                Menu_SetState(MENU_IDLE);
            } else if(key == '*') {
                fp_add_requested = 0;   // 取消时清除标记
                door_lock.state = LOCK_STATE_IDLE;
                Menu_SetState(MENU_IDLE);
            }
            break;

        // ---------- 指纹检测模式 ----------
        case LOCK_STATE_FP_CHECK:
            if(key == '*') {
                door_lock.state = LOCK_STATE_IDLE;
                Menu_SetState(MENU_IDLE);
            }
            break;

        // ---------- 修改密码模式 ----------
        case LOCK_STATE_CHANGE_PWD:
            if(key == '#') {
                if(door_lock.pwd_index < 4) {
                    Menu_ShowMessage("Min 4 digits");
                    Lock_Beep_Error();
                    break;
                }
                if(Password_Set(door_lock.password) == PWD_OK) {
                    Menu_ShowMessage("Changed OK");
                    Lock_Beep_Long();
                    door_lock.state = LOCK_STATE_UNLOCKED;
                    Menu_SetState(MENU_UNLOCKED);
                } else {
                    Menu_ShowMessage("Change Failed");
                    Lock_Beep_Error();
                }
                door_lock.pwd_index = 0;
                memset(door_lock.password, 0, 9);
                Menu_UpdatePassword(door_lock.password, 0);
            }
            else if(key == '*') {
                door_lock.state = LOCK_STATE_UNLOCKED;
                door_lock.pwd_index = 0;
                memset(door_lock.password, 0, 9);
                Menu_SetState(MENU_UNLOCKED);
                Menu_UpdatePassword(door_lock.password, 0);
            }
            else if(key >= '0' && key <= '9') {
                if(door_lock.pwd_index < 8) {
                    door_lock.password[door_lock.pwd_index++] = key;
                    Menu_UpdatePassword(door_lock.password, door_lock.pwd_index);
                } else {
                    Menu_ShowMessage("Max 8 digits");
                    Lock_Beep_Error();
                }
            }
            break;
			 case LOCK_STATE_SLEEP_CONFIRM:
					if (key == '#') {
							// 确认休眠
							door_lock.state = LOCK_STATE_IDLE;
							Menu_SetState(MENU_IDLE);
							g_manual_sleep_flag = 1;          // 设置标志，通知低功耗任务
					}
					else if (key == '*') {
							// 取消
							door_lock.state = LOCK_STATE_IDLE;
							Menu_SetState(MENU_IDLE);
					}
					else {
							// 忽略其他按键
							Lock_Beep_Error();
					}
					break;
        default:
            break;
    }
}

// ========== NFC 开门 ==========

void Lock_NFC_Open(void) {
    if (door_lock.state != LOCK_STATE_IDLE && door_lock.state != LOCK_STATE_INPUT_PASSWORD)
        return;
    
    door_lock.lock_status = 1;
    sg92r_turn_angle(90);
    door_lock.unlock_time = GetTick();
    door_lock.state = LOCK_STATE_UNLOCKED;
    door_lock.retry_count = 0;
    Menu_ShowMessage("NFC Unlocked!");
    Menu_SetState(MENU_UNLOCKED);
    Menu_UpdateLockStatus(1, door_lock.unlock_time);
}

void Lock_NFC_Fail(void) {
    Menu_SetState(MENU_NFC_FAIL);
    Menu_ShowMessage("Access Denied");
}

// ========== 远程开门 ==========

void Lock_Remote_Open(void) {
    if (door_lock.state != LOCK_STATE_IDLE && door_lock.state != LOCK_STATE_INPUT_PASSWORD) {
        printf("远程开门：当前状态不允许开门\r\n");
        return;
    }
    if (door_lock.lock_status == 1) {
        printf("远程开门：门已开锁\r\n");
        return;
    }
    printf("远程开门：执行开门动作\r\n");
    door_lock.lock_status = 1;
    sg92r_turn_angle(90);
    door_lock.unlock_time = GetTick();
    door_lock.state = LOCK_STATE_UNLOCKED;
    door_lock.retry_count = 0;
    Menu_ShowMessage("Remote Open!");
    Menu_SetState(MENU_UNLOCKED);
    Menu_UpdateLockStatus(1, door_lock.unlock_time);
}

// ========== 门锁状态更新 ==========

void Lock_Update(void) {
    // 错误锁定超时
    if (door_lock.state == LOCK_STATE_ERROR_LOCKED) {
        if (GetTick() - door_lock.lock_start_time > OPEN_TIME) {
            door_lock.state = LOCK_STATE_IDLE;
            door_lock.lock_start_time = 0;
            Menu_SetState(MENU_IDLE);
            Menu_Refresh();
        }
        return;
    }
    
    // 指纹检测模式
    if(door_lock.state == LOCK_STATE_FP_CHECK) {
        if(GetTick() - door_lock.fp_time > 10000) {
            door_lock.state = LOCK_STATE_IDLE;
            Menu_SetState(MENU_IDLE);
            return;
        }
        if(GetTick() - door_lock.fp_last_tick >= 300) {
            door_lock.fp_last_tick = GetTick();
            if(Finger_Check()) {
                door_lock.lock_status = 1;
                sg92r_turn_angle(90);
                door_lock.unlock_time = GetTick();
                door_lock.state = LOCK_STATE_UNLOCKED;
                door_lock.retry_count = 0;
                Menu_ShowMessage("Finger OK!");
                Menu_SetState(MENU_UNLOCKED);
                Menu_UpdateLockStatus(1, door_lock.unlock_time);
            }
        }
        return;
    }
    
    // 指纹添加模式超时
    if(door_lock.state == LOCK_STATE_FP_ADD) {
        if(GetTick() - door_lock.fp_time > 15000) {
            fp_add_requested = 0;   // 超时退出时清除标记
            door_lock.state = LOCK_STATE_IDLE;
            Menu_SetState(MENU_IDLE);
        }
        return;
    }

    // 开锁超时自动锁定
    if(door_lock.lock_status && door_lock.state == LOCK_STATE_UNLOCKED) {
        if(GetTick() - door_lock.unlock_time > 5000) {
            door_lock.lock_status = 0;
            door_lock.state = LOCK_STATE_IDLE;
            sg92r_turn_angle(0);
            Lock_Beep_Short();
            Menu_SetState(MENU_IDLE);
            Menu_UpdateLockStatus(0, 0);
        }
    }
    
    // NFC 失败自动恢复（2秒）
    static uint32_t fail_start_time = 0;
    static uint8_t fail_timer_running = 0;
    if (Menu_GetState() == MENU_NFC_FAIL) {
        if (!fail_timer_running) {
            fail_timer_running = 1;
            fail_start_time = GetTick();
        }
        if (GetTick() - fail_start_time > 2000) {
            Menu_SetState(MENU_IDLE);
            Menu_Refresh();
            fail_timer_running = 0;
        }
    } else {
        fail_timer_running = 0;
    }
}

// ========== 获取开锁状态 ==========

uint8_t Lock_IsUnlocked(void) {
    return door_lock.lock_status;
}
