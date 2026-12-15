#include <string.h>
#include <stdio.h>
#include "tim.h"
#include "usart2.h"      // 移植点：原 usart3.h
#include "as608.h"

u32 AS608Addr = 0xFFFFFFFF;   // 默认地址

/*==================== 串口底层：移植点只在这一片 ====================*/
// 串口发送一个字节
static void MYUSART_SendData(u8 data)
{
    while((USART2->SR & 0X40) == 0);   // 移植点：USART3 -> USART2
    USART2->DR = data;                 // 移植点：USART3 -> USART2
}
static void SendHead(void){ MYUSART_SendData(0xEF); MYUSART_SendData(0x01); }
static void SendAddr(void)
{
    MYUSART_SendData(AS608Addr >> 24);
    MYUSART_SendData(AS608Addr >> 16);
    MYUSART_SendData(AS608Addr >> 8);
    MYUSART_SendData(AS608Addr);
}
static void SendFlag(u8 flag){ MYUSART_SendData(flag); }
static void SendLength(int length){ MYUSART_SendData(length >> 8); MYUSART_SendData(length); }
static void Sendcmd(u8 cmd){ MYUSART_SendData(cmd); }
static void SendCheck(u16 check){ MYUSART_SendData(check >> 8); MYUSART_SendData(check); }

// 在接收缓冲区里找应答包头，waittime单位ms，返回整帧首地址
static u8 *JudgeStr(u16 waittime)
{
    char *data;
    char str[8];
    str[0]=0xef; str[1]=0x01;
    str[2]=AS608Addr>>24; str[3]=AS608Addr>>16;
    str[4]=AS608Addr>>8;  str[5]=AS608Addr;
    str[6]=0x07; str[7]='\0';
    USART2_RX_STA = 0;                 // 移植点：USART3_RX_STA -> USART2_RX_STA
    while(--waittime)
    {
        tim6_delay_ms(1);
        if(USART2_RX_STA & 0X8000)     // 移植点：一帧接收完成
        {
            USART2_RX_STA = 0;
            data = strstr((const char*)USART2_RX_BUF, (const char*)str);
            if(data) return (u8*)data;
        }
    }
    return 0;
}
/*==================== 底层结束 ====================*/

// 录入图像
u8 PS_GetImage(void)
{
    u16 temp; u8 ensure; u8 *data;
    SendHead(); SendAddr(); SendFlag(0x01); SendLength(0x03); Sendcmd(0x01);
    temp = 0x01+0x03+0x01; SendCheck(temp);
    data = JudgeStr(2000);
    ensure = data ? data[9] : 0xff;
    return ensure;
}
// 生成特征
u8 PS_GenChar(u8 BufferID)
{
    u16 temp; u8 ensure; u8 *data;
    SendHead(); SendAddr(); SendFlag(0x01); SendLength(0x04); Sendcmd(0x02);
    MYUSART_SendData(BufferID);
    temp = 0x01+0x04+0x02+BufferID; SendCheck(temp);
    data = JudgeStr(2000);
    ensure = data ? data[9] : 0xff;
    return ensure;
}
// 精确比对两枚特征
u8 PS_Match(void)
{
    u16 temp; u8 ensure; u8 *data;
    SendHead(); SendAddr(); SendFlag(0x01); SendLength(0x03); Sendcmd(0x03);
    temp = 0x01+0x03+0x03; SendCheck(temp);
    data = JudgeStr(2000);
    ensure = data ? data[9] : 0xff;
    return ensure;
}
// 搜索指纹
u8 PS_Search(u8 BufferID,u16 StartPage,u16 PageNum,SearchResult *p)
{
    u16 temp; u8 ensure; u8 *data;
    SendHead(); SendAddr(); SendFlag(0x01); SendLength(0x08); Sendcmd(0x04);
    MYUSART_SendData(BufferID);
    MYUSART_SendData(StartPage>>8); MYUSART_SendData(StartPage);
    MYUSART_SendData(PageNum>>8);   MYUSART_SendData(PageNum);
    temp = 0x01+0x08+0x04+BufferID+(StartPage>>8)+(u8)StartPage+(PageNum>>8)+(u8)PageNum;
    SendCheck(temp);
    data = JudgeStr(2000);
    if(data){ ensure=data[9]; p->pageID=(data[10]<<8)+data[11]; p->mathscore=(data[12]<<8)+data[13]; }
    else ensure=0xff;
    return ensure;
}
// 合并特征生成模板
u8 PS_RegModel(void)
{
    u16 temp; u8 ensure; u8 *data;
    SendHead(); SendAddr(); SendFlag(0x01); SendLength(0x03); Sendcmd(0x05);
    temp = 0x01+0x03+0x05; SendCheck(temp);
    data = JudgeStr(2000);
    ensure = data ? data[9] : 0xff;
    return ensure;
}
// 储存模板
u8 PS_StoreChar(u8 BufferID,u16 PageID)
{
    u16 temp; u8 ensure; u8 *data;
    SendHead(); SendAddr(); SendFlag(0x01); SendLength(0x06); Sendcmd(0x06);
    MYUSART_SendData(BufferID);
    MYUSART_SendData(PageID>>8); MYUSART_SendData(PageID);
    temp = 0x01+0x06+0x06+BufferID+(PageID>>8)+(u8)PageID; SendCheck(temp);
    data = JudgeStr(2000);
    ensure = data ? data[9] : 0xff;
    return ensure;
}
// 删除模板（从PageID起删N个）
u8 PS_DeletChar(u16 PageID,u16 N)
{
    u16 temp; u8 ensure; u8 *data;
    SendHead(); SendAddr(); SendFlag(0x01); SendLength(0x07); Sendcmd(0x0C);
    MYUSART_SendData(PageID>>8); MYUSART_SendData(PageID);
    MYUSART_SendData(N>>8);       MYUSART_SendData(N);
    temp = 0x01+0x07+0x0C+(PageID>>8)+(u8)PageID+(N>>8)+(u8)N; SendCheck(temp);
    data = JudgeStr(2000);
    ensure = data ? data[9] : 0xff;
    return ensure;
}
// 清空指纹库
u8 PS_Empty(void)
{
    u16 temp; u8 ensure; u8 *data;
    SendHead(); SendAddr(); SendFlag(0x01); SendLength(0x03); Sendcmd(0x0D);
    temp = 0x01+0x03+0x0D; SendCheck(temp);
    data = JudgeStr(2000);
    ensure = data ? data[9] : 0xff;
    return ensure;
}
// 写寄存器
u8 PS_WriteReg(u8 RegNum,u8 DATA)
{
    u16 temp; u8 ensure; u8 *data;
    SendHead(); SendAddr(); SendFlag(0x01); SendLength(0x05); Sendcmd(0x0E);
    MYUSART_SendData(RegNum); MYUSART_SendData(DATA);
    temp = RegNum+DATA+0x01+0x05+0x0E; SendCheck(temp);
    data = JudgeStr(2000);
    ensure = data ? data[9] : 0xff;
    return ensure;
}
// 读系统参数
u8 PS_ReadSysPara(SysPara *p)
{
    u16 temp; u8 ensure; u8 *data;
    SendHead(); SendAddr(); SendFlag(0x01); SendLength(0x03); Sendcmd(0x0F);
    temp = 0x01+0x03+0x0F; SendCheck(temp);
    data = JudgeStr(1000);
    if(data)
    {
        ensure=data[9];
        p->PS_max=(data[14]<<8)+data[15];
        p->PS_level=data[17];
        p->PS_addr=(data[18]<<24)+(data[19]<<16)+(data[20]<<8)+data[21];
        p->PS_size=data[23];
        p->PS_N=data[25];
    }
    else ensure=0xff;
    return ensure;
}
// 设置模块地址
u8 PS_SetAddr(u32 PS_addr)
{
    u16 temp; u8 ensure; u8 *data;
    SendHead(); SendAddr(); SendFlag(0x01); SendLength(0x07); Sendcmd(0x15);
    MYUSART_SendData(PS_addr>>24); MYUSART_SendData(PS_addr>>16);
    MYUSART_SendData(PS_addr>>8);  MYUSART_SendData(PS_addr);
    temp = 0x01+0x07+0x15+(u8)(PS_addr>>24)+(u8)(PS_addr>>16)+(u8)(PS_addr>>8)+(u8)PS_addr;
    SendCheck(temp);
    AS608Addr = PS_addr;
    data = JudgeStr(2000);
    ensure = data ? data[9] : 0xff;
    AS608Addr = PS_addr;
    return ensure;
}
// 高速搜索
u8 PS_HighSpeedSearch(u8 BufferID,u16 StartPage,u16 PageNum,SearchResult *p)
{
    u16 temp; u8 ensure; u8 *data;
    SendHead(); SendAddr(); SendFlag(0x01); SendLength(0x08); Sendcmd(0x1b);
    MYUSART_SendData(BufferID);
    MYUSART_SendData(StartPage>>8); MYUSART_SendData(StartPage);
    MYUSART_SendData(PageNum>>8);   MYUSART_SendData(PageNum);
    temp = 0x01+0x08+0x1b+BufferID+(StartPage>>8)+(u8)StartPage+(PageNum>>8)+(u8)PageNum;
    SendCheck(temp);
    data = JudgeStr(2000);
    if(data){ ensure=data[9]; p->pageID=(data[10]<<8)+data[11]; p->mathscore=(data[12]<<8)+data[13]; }
    else ensure=0xff;
    return ensure;
}
// 读有效模板个数
u8 PS_ValidTempleteNum(u16 *ValidN)
{
    u16 temp; u8 ensure; u8 *data;
    SendHead(); SendAddr(); SendFlag(0x01); SendLength(0x03); Sendcmd(0x1d);
    temp = 0x01+0x03+0x1d; SendCheck(temp);
    data = JudgeStr(2000);
    if(data){ ensure=data[9]; *ValidN=(data[10]<<8)+data[11]; }
    else ensure=0xff;
    return ensure;
}
// 握手
u8 PS_HandShake(u32 *PS_Addr)
{
    SendHead(); SendAddr();
    MYUSART_SendData(0x01); MYUSART_SendData(0x00); MYUSART_SendData(0x00);
    tim6_delay_ms(200);
    if(USART2_RX_STA & 0X8000)   // 移植点
    {
        if(USART2_RX_BUF[0]==0xEF && USART2_RX_BUF[1]==0x01 && USART2_RX_BUF[6]==0x07)
        {
            *PS_Addr=(USART2_RX_BUF[2]<<24)+(USART2_RX_BUF[3]<<16)
                    +(USART2_RX_BUF[4]<<8)+USART2_RX_BUF[5];
            USART2_RX_STA=0;
            return 0;
        }
        USART2_RX_STA=0;
    }
    return 1;
}
// 确认码转中文（已修复原代码 case 0x0b 漏 break 的问题）
const char *EnsureMessage(u8 ensure)
{
    const char *p;
    switch(ensure)
    {
        case 0x00: p="OK"; break;
        case 0x01: p="数据包接收错误"; break;
        case 0x02: p="传感器上没有手指"; break;
        case 0x03: p="录入指纹图像失败"; break;
        case 0x04: p="指纹太干或太淡"; break;
        case 0x05: p="指纹太湿或太糊"; break;
        case 0x06: p="指纹图像太乱"; break;
        case 0x07: p="指纹特征点太少"; break;
        case 0x08: p="指纹不匹配"; break;
        case 0x09: p="没有搜索到指纹"; break;
        case 0x0a: p="特征合并失败"; break;
        case 0x0b: p="地址序号超出范围"; break;
        case 0x10: p="删除模板失败"; break;
        case 0x11: p="清空指纹库失败"; break;
        case 0x15: p="缓冲区内无有效图像"; break;
        case 0x18: p="读写FLASH出错"; break;
        case 0x19: p="未定义错误"; break;
        case 0x1a: p="无效寄存器号"; break;
        case 0x1b: p="寄存器内容错误"; break;
        case 0x1c: p="记事本页码错误"; break;
        case 0x1f: p="指纹库满"; break;
        case 0x20: p="地址错误"; break;
        default:   p="返回确认码有误"; break;
    }
    return p;
}
