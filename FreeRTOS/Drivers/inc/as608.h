#ifndef __AS608_H
#define __AS608_H
#include "stm32f10x.h"          // 提供 u8/u16/u32（sys.h 已包含 stm32f10x.h）

#define CharBuffer1 0x01    // 特征缓冲区1
#define CharBuffer2 0x02    // 特征缓冲区2
#define MAX_ID      100     // 指纹库最大搜索ID

extern u32 AS608Addr;       // 模块地址，默认 0xFFFFFFFF

// 搜索结果
typedef struct
{
    u16 pageID;             // 匹配到的指纹ID
    u16 mathscore;          // 匹配得分
} SearchResult;

// 模块系统参数
typedef struct
{
    u16 PS_max;             // 最大指纹容量
    u8  PS_level;           // 安全等级
    u32 PS_addr;
    u8  PS_size;            // 数据包大小
    u8  PS_N;               // 波特率基数N
} SysPara;

/*———————————————— 基础指令（协议层，与硬件无关）————————————————*/
u8 PS_GetImage(void);                                          // 录入图像
u8 PS_GenChar(u8 BufferID);                                    // 生成特征
u8 PS_Match(void);                                             // 精确比对两枚特征
u8 PS_Search(u8 BufferID,u16 StartPage,u16 PageNum,SearchResult *p);       // 搜索
u8 PS_RegModel(void);                                          // 合并特征生成模板
u8 PS_StoreChar(u8 BufferID,u16 PageID);                       // 储存模板
u8 PS_DeletChar(u16 PageID,u16 N);                             // 删除模板
u8 PS_Empty(void);                                             // 清空指纹库
u8 PS_WriteReg(u8 RegNum,u8 DATA);                             // 写系统寄存器
u8 PS_ReadSysPara(SysPara *p);                                 // 读系统参数
u8 PS_SetAddr(u32 addr);                                       // 设置模块地址
u8 PS_HighSpeedSearch(u8 BufferID,u16 StartPage,u16 PageNum,SearchResult *p); // 高速搜索
u8 PS_ValidTempleteNum(u16 *ValidN);                           // 读有效模板个数
u8 PS_HandShake(u32 *PS_Addr);                                 // 与模块握手
const char *EnsureMessage(u8 ensure);                          // 确认码转中文

#endif
