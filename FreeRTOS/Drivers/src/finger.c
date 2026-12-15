#include <stdio.h>
#include "tim.h"
#include "as608.h"
#include "usart2.h"
#include "finger.h"

#define FINGER_LIB_NUM   100     // 指纹库搜索范围 0~99
#define FINGER_WAIT_MS   10000   // 录入时等待手指超时 10s

static u16 s_match_id = 0xFFFF;
static u16 s_match_score = 0;

// 总初始化：串口2 + WAK感应脚PB7（下拉输入，有手指模块输出高）
void Finger_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    usart2_init(57600);         // AS608默认波特率57600

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_7;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;   // 上拉输入（AS608 WAK 为开漏输出，必须上拉才能读到高电平）
    GPIO_Init(GPIOB, &GPIO_InitStructure);
}

u8 Finger_WAK(void)
{
    return GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_7);
}

// 基于 AS608 模块状态检测是否有手指（绕开被 EEPROM 占用的 PB7/WAK，推荐使用）
u8 Finger_DetectFinger(void)
{
    u8 r = PS_GetImage();       // 0x00=已取到图像(有手指)，0x02=无手指
    return (r == 0x00);
}
u16 Finger_GetID(void)   { return s_match_id; }
u16 Finger_GetScore(void){ return s_match_score; }

// 等待手指按下并完成一次取图，1=成功 0=超时
static u8 Finger_WaitPress(void)
{
    u16 t = 0; u8 r;
    while(t < FINGER_WAIT_MS)
    {
        r = PS_GetImage();
        if(r == 0x00) return 1;                 // 已取到图像
        if(r != 0x02) printf("取图异常:%s\r\n", EnsureMessage(r)); // 0x02无手指属正常
        tim6_delay_ms(10);
        t += 10;
    }
    return 0;
}
// 等待手指松开（避免同一次按压被当成第二次）
static void Finger_WaitRelease(void)
{
    u16 t = 0;
    while(PS_GetImage() != 0x02 && t < 3000) { tim6_delay_ms(10); t += 10; }
}

/*================ 增加指纹（按两次）================*/
u8 Finger_Add(u16 id)
{
    u8 r;
		printf("录入指纹 ID=%d,请把手指放上模块\r\n",id);
		if(!Finger_WaitPress()){printf("超时:未检测到手指，录入取消\r\n"); return 0;}
   
		r = PS_GenChar(CharBuffer1);               // 第一次 -> 缓冲区1
    if(r != 0x00){ printf("第一次生成特征失败:%s\r\n", EnsureMessage(r)); return 0; }
    printf("第一次采集成功，请松开手指\r\n");
    Finger_WaitRelease();
    tim6_delay_ms(300);
//返回确认码有误
    printf(">> 请再按一次同一根手指\r\n");
    if(!Finger_WaitPress()){ printf("第二次超时，录入取消\r\n"); return 0; }

    r = PS_GenChar(CharBuffer2);               // 第二次 -> 缓冲区2
    if(r != 0x00){ printf("第二次生成特征失败:%s\r\n", EnsureMessage(r)); return 0; }

    r = PS_Match();                            // 两次必须是同一手指
    if(r != 0x00){ printf("两次指纹不一致，录入失败\r\n"); return 0; }

    r = PS_RegModel();                         // 合并成模板
    if(r != 0x00){ printf("生成模板失败:%s\r\n", EnsureMessage(r)); return 0; }

    r = PS_StoreChar(CharBuffer1, id);         // 存入模块Flash的id号
    if(r != 0x00){ printf("存储失败:%s\r\n", EnsureMessage(r)); return 0; }

    printf(">> 指纹录入成功，ID=%d\r\n", id);
    return 1;
}

/*================ 指纹核对（非阻塞，主循环反复调用）================
 * 没手指 / 取图失败 / 生成特征失败 / 搜不到 -> 返回0
 * 匹配成功 -> 记录ID与得分，返回1                                      */
u8 Finger_Check(void)
{
    SearchResult res;
    u8 r;

    r = PS_GetImage();
    if(r != 0x00) return 0;                    // 没手指直接返回0，不阻塞

    r = PS_GenChar(CharBuffer1);
    if(r != 0x00) return 0;

    r = PS_HighSpeedSearch(CharBuffer1, 0, FINGER_LIB_NUM, &res);
    if(r == 0x00)                              // 核对通过
    {
        s_match_id = res.pageID;
        s_match_score = res.mathscore;
        Finger_WaitRelease();                  // 等松手，防止按住不放重复触发
        return 1;
    }
    return 0;                                  // 核对失败（0x09=没搜到等）
}

/*================ 删除指定指纹 ================*/
u8 Finger_Del(u16 id)
{
    if(PS_DeletChar(id, 1) == 0x00)
    {
        printf(">> 已删除指纹 ID=%d\r\n", id);
        return 1;
    }
    printf(">> 删除指纹 ID=%d 失败\r\n", id);
    return 0;
}

/*================ 清空指纹库 ================*/
u8 Finger_Empty(void)
{
    if(PS_Empty() == 0x00)
    {
        printf(">> 指纹库已全部清空\r\n");
        return 1;
    }
    printf(">> 清空指纹库失败\r\n");
    return 0;
}
//delay_ms
