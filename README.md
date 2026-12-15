# 智能门锁 · STM32F103

基于 STM32F103ZET6 的智能门锁系统。支持**密码 / 指纹 / RFID** 三种本地开锁方式，并通过 **ESP8266 接入巴法云**实现手机远程开门。项目包含**裸机**与 **FreeRTOS** 两套实现，功能一致、架构不同，用于对照学习前后台程序与多任务程序的设计差异。

## 功能特性

- **密码开锁**：4×4 矩阵键盘输入，密码存储于 W25Q128，支持首次设置、修改、清除，支持管理密码
- **指纹开锁**：AS608 光学指纹模块，支持录入、比对、删除指纹
- **RFID 开锁**：RC522 读卡，卡号可存储与管理
- **舵机模拟门锁**：SG92R 由 PWM 控制开合角度，开门后超时自动回锁
- **OLED 交互界面**：菜单式操作，显示输入状态、操作提示与结果
- **远程控制**：ESP8266 以 TCP 透传方式连接巴法云，支持 `open` / `close` / `sleep` 指令，50 s 心跳保活、断线 25 s 自动重连
- **低功耗**：无操作 30 s 自动熄屏并进入 STOP 模式；按键长按可主动休眠；PA0 外部中断唤醒，唤醒后重新初始化外设并恢复联网
- **资源外置**：汉字字库与界面图片存放在 W25Q128，`User/main.c` 中的 `Write` 宏控制是否烧写

## 系统框图

![系统框图](docs/system-architecture.png)

## 两套实现对比

| 对比项 | `baremetal/` | `FreeRTOS/` |
|---|---|---|
| 程序架构 | 前后台系统，`while(1)` 轮询 | 抢占式多任务，6 个任务 + 队列/信号量 |
| 按键响应 | 主循环每轮扫描 | 独立任务，10 ms 周期，事件入队 |
| NFC 轮询 | 主循环内 1 s 节拍 | 独立任务，1 s 周期 |
| 网络处理 | 主循环内轮询 | 独立任务，100 ms 周期 + 重连/心跳 |
| 屏幕刷新 | 直接调用 `Menu_Refresh()` | 信号量触发，由 OLED 任务刷新 |
| 休眠管理 | 主循环判断空闲时间 | 最低优先级任务统一管理 |
| 适用场景 | 入门理解外设与状态机 | 理解任务划分、优先级与任务间通信 |

## 硬件资源

主控 **STM32F103ZET6**（Cortex-M3，72 MHz），Keil Pack `Keil.STM32F1xx_DFP.2.4.1`。

| 模块 | 型号 | 接口 | 引脚 / 参数 |
|---|---|---|---|
| OLED | SSD1306（SPI） | SPI2 | SCK PB13、MOSI PB15、CS PG4、DC PB5、RES PG11 |
| RFID | RC522 | SPI1 | NSS PA4、SCK PA5、MISO PA6、MOSI PA7、RST PG9（高有效） |
| 外部 Flash | W25Q128 | SPI2（与 OLED 共用总线，片选独立） | CS PB12 |
| 指纹模块 | AS608 | USART2 | TX PA3 / RX PA2，波特率 57600，WAK 感应输出 PB7 |
| WiFi 模块 | ESP8266 | USART3 | TX PB11 / RX PB10，波特率 115200，RST PE0 |
| 门锁舵机 | SG92R | TIM4_CH1 PWM | PB6，50 Hz，脉宽 0.5–2.5 ms，`sg92r_turn_angle()` 控制角度 |
| 矩阵键盘 | 4×4 | GPIO | 行 PF0–PF3，列 PF4–PF7 |
| 蜂鸣器 | — | GPIO | PG7 |
| 唤醒输入 | — | EXTI0 | PA0 上升沿唤醒 |

调试串口为 **USART1（PA9/PA10，115200）**，用于打印运行日志，也可配合上位机走串口 ISP 烧录。

## 软件架构

### 裸机版

主循环按固定节拍轮询各功能，状态机集中管理锁的开关逻辑：

```
初始化外设 → 连接巴法云 → while(1)
    ├─ Key_Scan_NonBlocking() / Key_GetPressed()    按键事件
    ├─ Lock_Update()                                超时自动回锁、指纹检测
    ├─ 每 1 s：ID_Config()                          NFC 寻卡
    ├─ 每 50 s：ESP8266_Heartbeat()                 心跳
    ├─ ESP8266_ProcessMessage()                     云端指令
    └─ 空闲 ≥ 30 s 或收到 sleep 指令 → Enter_StopMode()
```

代码分为三层：`User/`（业务与状态机）、`Drivers/`（外设驱动，每个模块一对 `.c/.h`）、`Libs/`（ST 标准外设库与 CMSIS）。

### FreeRTOS 版

内核 **FreeRTOS Kernel V10.5.1**，内存管理 `heap_4`，堆 17 KB，系统节拍 1000 Hz，优先级共 5 级，NVIC 分组 4。

| 任务 | 优先级 | 栈 | 职责 |
|---|---|---|---|
| `KeyScanTask` | 3 | 128 | 每 10 ms 扫描键盘，按键值送入 `xKeyQueue` |
| `LockStateTask` | 2 | 256 | 消费按键与命令队列，驱动锁状态机，周期调用 `Lock_Update()` |
| `NFCPollTask` | 2 | 128 | 每 1 s 寻卡，成功时向 `xCmdQueue` 投递开锁命令 |
| `ESP8266Task` | 1 | 256 | 处理云端指令，断线重连与心跳 |
| `OLEDUpdateTask` | 1 | 128 | 等待信号量，收到后刷新界面 |
| `LowPowerTask` | 0 | 128 | 每 1 s 检查空闲时间，满足条件调用 `Enter_StopMode()` |

任务间通信对象：

| 对象 | 类型 | 用途 |
|---|---|---|
| `xKeyQueue` | 队列（10 × char） | 按键任务 → 状态机任务 |
| `xCmdQueue` | 队列（5 × uint8） | NFC / 网络任务 → 状态机任务（`0x01` 刷卡开锁、`0x02` 远程开锁） |
| `xOLEDSemaphore` | 二值信号量 | 任意任务 → OLED 刷新任务 |
| `printf_mutex` | 互斥量 | 保护多任务下的串口打印 |

休眠函数 `Enter_StopMode()` 在挂起调度器、关闭非必要外设时钟后进入 STOP 模式，唤醒后重新初始化外设并恢复调度，避免中断优先级分组与外设状态错乱。

## 目录结构

```
smart-door-lock/
├── docs/
│   └── system-architecture.png     系统框图
├── baremetal/                      裸机版
│   ├── Doc/                        参考资料
│   ├── Drivers/                    外设驱动（inc / src）
│   ├── Libs/                       CMSIS + STM32F10x 标准外设库
│   ├── User/                       main.c、中断服务、配置文件
│   └── project/                    Keil 工程 stm32f103_std_door.uvprojx
└── FreeRTOS/                       FreeRTOS 版
    ├── Doc/
    ├── Drivers/
    ├── Libs/
    ├── Middleware/FreeRTOS/        FreeRTOS 内核与移植层（ARM_CM3、heap_4）
    ├── User/                       main.c、freeRTOS_door.c（任务实现）
    └── project/                    Keil 工程 stm32f103_std_door.uvprojx
```

## 编译与烧录

1. 安装 **Keil MDK 5.x** 与 `Keil.STM32F1xx_DFP.2.4.1` 器件包
2. 打开对应版本的 `project/stm32f103_std_door.uvprojx`
3. 本仓库未包含 `*.uvoptx`（保存的是各自电脑的调试器配置与绝对路径），首次打开需在 **Options for Target → Debug** 中选择自己的 ST-Link / J-Link
4. `Rebuild` 编译，`Download` 烧录
5. 打开串口助手连接 USART1（115200）查看日志

> 编译产物（`Objects/`、`Listings/`、`*.o`、`*.axf` 等）与 Keil 个人界面配置已通过 `.gitignore` 排除，克隆后重新编译即可生成。

## 使用说明

- **默认密码**：`123456`（最长 8 位），首次使用建议进入菜单修改；密码、卡号存于 W25Q128，掉电不丢
- **键盘布局**：4×4 矩阵按键的键值与功能映射见 `Drivers/src/key.c` 中的 `key_map` 表
- **云平台配置**：在 `Drivers/inc/esp8266.h` 中填写 `WIFI_SSID`、`WIFI_PASSWORD`、`BEMFA_UID`、`BEMFA_TOPIC`，编译烧录后设备上电自动连接，连接成功会蜂鸣一声
- **远程指令**：在巴法云控制台向对应主题发送 `open` 开门、`close` 关门、`sleep` 进入低功耗
- **休眠唤醒**：无操作 30 s 或收到 `sleep` 后熄屏休眠，按 PA0 对应按键（上升沿）唤醒
- **资源烧写**：仅首次需要把字库与图片写入 W25Q128，将 `User/main.c` 中 `#define Write` 改为 `1`，烧录一次后再改回 `0`，避免每次上电重复擦写

## 注意事项

- 仓库中的 ESP8266 配置为占位/示例值，请替换成本地网络与自己的云平台账号，**不要提交真实 WiFi 密码和 UID**
- 密码以明文形式存于 W25Q128，仅适用于教学演示，实际产品应改为加盐哈希存储
- 低功耗唤醒后会重新初始化外设，调整初始化顺序时需同步修改 `Enter_StopMode()` 的恢复流程
- 两个版本各自保留一份驱动副本，修改驱动逻辑时注意同步，避免行为不一致

## 参考与致谢

- ST **STM32F10x 标准外设库 V3.5**
- **FreeRTOS Kernel V10.5.1**（Amazon Web Services）
- 巴法云（TCP 透传接入）

## 许可

本仓库暂未指定开源协议。
