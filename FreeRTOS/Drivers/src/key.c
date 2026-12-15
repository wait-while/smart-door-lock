#include "key.h"
#include "tim.h"      // 使用 GetTick()

// ========== 按键映射表 ==========
const char key_map[4][4] = {
    {'1', '2', '3', 'A'},
    {'4', '5', '6', 'B'},
    {'7', '8', '9', 'C'},
    {'*', '0', '#', 'D'}
};

// ========== 状态机枚举 ==========
typedef enum {
    KEY_STATE_IDLE,          // 空闲
    KEY_STATE_DEBOUNCE,      // 消抖
    KEY_STATE_PRESSED,       // 已按下
    KEY_STATE_RELEASE        // 释放确认（本代码未使用）
} KeyState_t;

// ========== 同键防连发窗口 ==========
#define KEY_REPEAT_GUARD_MS 50   // 释放后50ms内同键再次出现视为弹跳/连发，抑制

// ========== 状态机结构体 ==========
typedef struct {
    KeyState_t state;        // 当前状态
    uint32_t last_time;      // 上次状态变化的时间
    uint32_t release_time;   // 上次释放的时刻（防连发用）
    char key_value;          // 检测到的按键值
    char last_key;           // 上一次返回的按键值（防连发用）
    uint8_t key_ready;       // 是否有新按键等待读取
    uint8_t key_processed;   // 按键是否已被处理
} KeyScanner_t;

static KeyScanner_t key_scanner = {
    .state = KEY_STATE_IDLE,
    .last_time = 0,
    .release_time = 0,
    .key_value = 0,
    .last_key = 0,
    .key_ready = 0,
    .key_processed = 0
};

// ========== 静态函数声明 ==========
static char ScanSingleRow(uint8_t row);
static char ScanAllRows(void);

// ========== 键盘GPIO初始化 ==========
void Key_GPIO_Config(void) {
    GPIO_InitTypeDef GPIO_InitStructure;
    
    // 使能GPIOF时钟
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOF, ENABLE);
    
    // 行线：PF0~PF3 推挽输出
    GPIO_InitStructure.GPIO_Pin = ROW1_PIN | ROW2_PIN | ROW3_PIN | ROW4_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(ROW_PORT, &GPIO_InitStructure);
    
    // 列线：PF4~PF7 上拉输入
    GPIO_InitStructure.GPIO_Pin = COL1_PIN | COL2_PIN | COL3_PIN | COL4_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(COL_PORT, &GPIO_InitStructure);
}

// ========== 扫描单行 ==========
static char ScanSingleRow(uint8_t row) {
    uint16_t col_pins[4] = {COL1_PIN, COL2_PIN, COL3_PIN, COL4_PIN};
    
    // 所有行置高
    GPIO_SetBits(ROW_PORT, ROW1_PIN | ROW2_PIN | ROW3_PIN | ROW4_PIN);
    
    // 当前行拉低
    switch(row) {
        case 0: GPIO_ResetBits(ROW_PORT, ROW1_PIN); break;
        case 1: GPIO_ResetBits(ROW_PORT, ROW2_PIN); break;
        case 2: GPIO_ResetBits(ROW_PORT, ROW3_PIN); break;
        case 3: GPIO_ResetBits(ROW_PORT, ROW4_PIN); break;
        default: break;
    }
    
    // 检测各列
    for(uint8_t col = 0; col < 4; col++) {
        if(GPIO_ReadInputDataBit(COL_PORT, col_pins[col]) == Bit_RESET) {
            return key_map[row][col];
        }
    }
    return 0;
}

// ========== 扫描所有行 ==========
static char ScanAllRows(void) {
    char key;
    for(uint8_t row = 0; row < 4; row++) {
        key = ScanSingleRow(row);
        if(key != 0) {
            return key;
        }
    }
    return 0;
}

// ========== 非阻塞按键扫描（状态机）==========
void Key_Scan_NonBlocking(void) {
    char key;
    uint32_t current_time = GetTick();

    switch(key_scanner.state) {
        // ============================================================
        case KEY_STATE_IDLE:
        // ============================================================
            key = ScanAllRows();
            if(key != 0) {
                // 按下立即生效：响应零延迟
                key_scanner.key_value = key;
                key_scanner.key_ready = 1;
                key_scanner.key_processed = 0;
                key_scanner.state = KEY_STATE_PRESSED;
            }
            break;

        // ============================================================
        case KEY_STATE_PRESSED:
        // ============================================================
            if(key_scanner.key_processed) {
                // 已被主循环读取，检测释放
                key = ScanAllRows();
                if(key == 0) {
                    // 记录释放时刻（供 Key_GetPressed 防弹跳连发）
                    key_scanner.release_time = current_time;
                    // 立即回 IDLE：无释放消抖，连续快速按不吞键
                    key_scanner.state = KEY_STATE_IDLE;
                    key_scanner.key_value = 0;
                    key_scanner.key_ready = 0;
                }
            }
            // key_processed==0 时等待主循环读取
            break;

        default:
            key_scanner.state = KEY_STATE_IDLE;
            break;
    }
}

// ========== 获取按键值（非阻塞，按一次返回一次）==========
char Key_GetPressed(void) {
    if(key_scanner.key_ready && !key_scanner.key_processed) {
        char temp = key_scanner.key_value;
        uint32_t now = GetTick();
        // 同键在释放后 KEY_REPEAT_GUARD_MS 内再次出现 → 弹跳/连发，抑制
        if(temp == key_scanner.last_key &&
           (now - key_scanner.release_time) < KEY_REPEAT_GUARD_MS) {
            key_scanner.key_processed = 1;
            return 0;
        }
        key_scanner.last_key = temp;
        key_scanner.key_processed = 1;   // 标记已处理
        return temp;
    }
    return 0;
}

// ========== 阻塞式获取按键（调试用）==========
char Key_GetPressed_Blocking(void) {
    char key;
    while(1) {
        Key_Scan_NonBlocking();
        key = Key_GetPressed();
        if(key != 0) {
            return key;
        }
        // 给其他任务留点时间
        // 用定时器延时代替Delay_Ms
        uint32_t start = GetTick();
        while((GetTick() - start) < 10);
    }
}
