#include "oled.h"
#include "oledfont.h"
#include "w25q_resource.h"


// 显存缓冲区：8页 × 128列 = 1024字节
// 按页顺序存放，每页128字节
static uint8_t OLED_Buffer[1024];


void OLED_Display_Off(void)
{
	OLED_WriteCmd(0x8D);	 //SET DCDC命令
	OLED_WriteCmd(0x10);	 //DCDC OFF
	OLED_WriteCmd(0xAE);	 //DISPLAY OFF
}

void OLED_Display_On(void)
{
	OLED_WriteCmd(0x8D);   //SET DCDC命令
	OLED_WriteCmd(0x14);   //DCDC ON
	
	OLED_WriteCmd(0xAF);   //DISPLAY ON
}

//黑屏
void OLED_Clear(void) {
	for (uint16_t i = 0; i < 1024; i++) {
        OLED_Buffer[i] = 0x00;
    }
}

void OLED_Init(void){
	GPIO_InitTypeDef gpio_instruct;
	//开启GPIO时钟PG4片选，PB5 DC线,PG11 RES
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOG|RCC_APB2Periph_GPIOB,ENABLE);
	gpio_instruct.GPIO_Speed=GPIO_Speed_50MHz;
	gpio_instruct.GPIO_Mode=GPIO_Mode_Out_PP;
	gpio_instruct.GPIO_Pin=GPIO_Pin_4|GPIO_Pin_11;
	GPIO_Init(GPIOG, &gpio_instruct);
	gpio_instruct.GPIO_Pin=GPIO_Pin_5;
	GPIO_Init(GPIOB, &gpio_instruct);

	GPIO_ResetBits(GPIOG,GPIO_Pin_11);
	tim6_delay_ms(50);
	GPIO_SetBits(GPIOG,GPIO_Pin_11);//进行复位操作
	tim6_delay_ms(10);
	
	spi2_init(SPI_MODE_0);//初始化spi
	oled_cs_off();//初始失能
	OLED_DC_Clr();//初始状态
	
	// 1. 关闭显示（配置期间避免屏幕闪烁或误动作）
	OLED_WriteCmd(0xAE); // Display OFF

	// 2. 设置时钟分频因子 / 振荡器频率
	OLED_WriteCmd(0xD5); // 时钟分频寄存器
	OLED_WriteCmd(0x80); // 分频系数 = 1，频率 = 默认（约 100 FPS）

	// 3. 设置多路复用率（行数）
	OLED_WriteCmd(0xA8); // 多路复用寄存器
	OLED_WriteCmd(0x3F); // 64 行（适用于 128x64 屏）

	// 4. 设置显示偏移
	OLED_WriteCmd(0xD3); // 偏移寄存器
	OLED_WriteCmd(0x00); // 无偏移

	// 5. 设置起始行（从 RAM 的第 0 行开始映射）
	OLED_WriteCmd(0x40); // 起始行 = 0

	// 6. 使能电荷泵（内部升压电路）—— 必须！否则像素无电压
	OLED_WriteCmd(0x8D); // 电荷泵控制寄存器
	OLED_WriteCmd(0x14); // 0x14 = 使能，0x10 = 禁用

	// 7. 设置寻址模式（决定数据写入方式）
	OLED_WriteCmd(0x20); // 寻址模式寄存器
	OLED_WriteCmd(0x02); // 0x02 = 页寻址模式（每页 8 行，共 8 页）

	// 8. 设置段（列）映射和 COM（行）扫描方向（决定屏幕正反）
	OLED_WriteCmd(0xA1); // 0xA1 = 列正常映射（0xA0 为左右镜像）
	OLED_WriteCmd(0xC8); // 0xC8 = 行正常扫描（0xC0 为上下翻转）

	// 9. COM 引脚硬件配置（针对 64 行）
	OLED_WriteCmd(0xDA); // COM 引脚配置寄存器
	OLED_WriteCmd(0x12); // 常用值 0x12（左右 COM 独立）

	// 10. 设置对比度（亮度）
	OLED_WriteCmd(0x81); // 对比度寄存器
	OLED_WriteCmd(0xCF); // 0xCF 是推荐值（范围 0x00~0xFF，值越大越亮）

	// 11. 设置预充电周期（影响显示质量）
	OLED_WriteCmd(0xD9); // 预充电周期寄存器
	OLED_WriteCmd(0xF1); // 充电 15 个时钟，放电 1 个时钟

	// 12. 设置 VCOM 检测电平（影响对比度稳定性）
	OLED_WriteCmd(0xDB); // VCOM 电平寄存器
	OLED_WriteCmd(0x40); // 常用推荐值

	// 13. 整体显示控制
	OLED_WriteCmd(0xA4); // 显示内容跟随 RAM（0xA4），若设为 0xA5 则全屏点亮（测试用）
	OLED_WriteCmd(0xA6); // 正常显示（0xA6），若设为 0xA7 则为反显

	// 14. 关闭滚动（避免意外滚动效果）
	OLED_WriteCmd(0x2E); // 停止滚动

	// 15. 开启显示（屏幕点亮）
	OLED_WriteCmd(0xAF); // Display ON
	
	OLED_Clear();//息屏

}

static void OLED_WriteByte(uint8_t byte, uint8_t cmd_or_data){
    oled_cs_on();          //使能
    if (cmd_or_data == OLED_CMD)
        OLED_DC_Clr();     //命令模式
    else
        OLED_DC_Set();     //写数据模式
    spi2_read_write(byte);
    oled_cs_off();         //失能
}

void OLED_WriteCmd(uint8_t cmd){
    OLED_WriteByte(cmd, OLED_CMD);
}

void OLED_WriteData(uint8_t data){
    OLED_WriteByte(data, OLED_DATA);
}

/*****************************
//OLED的显存
//存放格式如下.
//[0]0 1 2 3 ... 127	
//[1]0 1 2 3 ... 127	
//[2]0 1 2 3 ... 127	
//[3]0 1 2 3 ... 127	
//[4]0 1 2 3 ... 127	
//[5]0 1 2 3 ... 127	
//[6]0 1 2 3 ... 127	
//[7]0 1 2 3 ... 127

page:页（0-7）
column:列起始地址（0-121）宽度为6
ch:显示的字符
*****************************/
void OLED_ShowChar_6x8(uint8_t page, uint8_t column, char ch) {
    if (ch < 32 || ch > 126) return;
    if (page > 7 || column > 121) return;

    uint16_t offset = ch - ' ';
    uint16_t base = page * 128 + column;   // 计算缓冲区起始偏移
    for (uint8_t i = 0; i < 6; i++) {
        // 注意：只写入6列，超出部分不覆盖（原列地址自动+1）
        OLED_Buffer[base + i] = F6x8[offset][i];
    }
}


/*****************************
在指定位置显示一个 6×8 的字符串（自动换行）
page   : 起始页 (0~7)
column : 起始列 (0~122)
str    : 要显示的字符串（以 '\0' 结尾）
mode   :0为不自动换行，1为自动换行;
*****************************/

void OLED_ShowString_6x8(uint8_t page, uint8_t column, char *str, uint8_t mode){
    // 如果起始位置已经超出屏幕范围，直接返回
    if (page > 7 || column > 122) return;
    while (*str) {
			// 检查当前字符是否能放在当前行（剩余列数是否足够）
			if (column > 122) {          // 列超出最大允许起始列（128-6=122）
				if(mode==1){
					page++;                  // 换到下一页
					column = 0;              // 列回到起始
					if (page > 7) break;     // 超出屏幕页数，截断
				}else break;
			}
			// 显示当前字符
			OLED_ShowChar_6x8(page, column, *str);
			// 更新位置：列右移 6 个像素
			column += 6;
			str++;
    }
}

/*****************************
在指定位置显示一个 8×16 的 ASCII 字符
page   : 上半部分所在页 (0~6)，下半部分在 page+1
column : 列起始地址 (0~119)，宽度为 8
ch     : 要显示的字符 (32~126)
*****************************/
void OLED_ShowChar_8x16(uint8_t page, uint8_t column, char ch) {
    if (ch < 32 || ch > 126) return;
    if (page > 6 || column > 119) return;

    uint16_t offset = (ch - ' ') * 16;
    uint16_t base_upper = page * 128 + column;
    uint16_t base_lower = (page + 1) * 128 + column;

    // 上半部分（8字节）
    for (uint8_t i = 0; i < 8; i++) {
        OLED_Buffer[base_upper + i] = F8X16[offset + i];
    }
    // 下半部分（8字节）
    for (uint8_t i = 8; i < 16; i++) {
        OLED_Buffer[base_lower + (i - 8)] = F8X16[offset + i];
    }
}

/*****************************
在指定位置显示一个 8×16 的字符串（自动换行）
page   : 起始页 (0~7)
column : 起始列 (0~122)
str    : 要显示的字符串（以 '\0' 结尾）
mode   :0为不自动换行，1为自动换行;
*****************************/
void OLED_ShowString_8x16(uint8_t page, uint8_t column, char *str, uint8_t mode){
    if (page > 6 || column > 119) return;

    while (*str) {
        // 检查是否需要换行（每个字符宽度 8）
        if (column > 119) {
            if (mode == 1) {
                page += 2;           // 8x16 占 2 页，换行时跳 2 页
                column = 0;
                if (page > 6) break; // 超出屏幕范围
            } else {
                break;               // 不换行则截断
            }
        }
        OLED_ShowChar_8x16(page, column, *str);
        column += 8;                 // 字符宽度 8
        str++;
    }
}


#if 0
/**********************************************************************
在指定位置显示一个 16×16 的中文字符
page   : 上半部分所在页 (0~6)，下半部分在 page+1
column : 列起始地址 (0~111)，字符宽度16
index  : 汉字在 Hzk 数组中的索引（0 对应 "中"，1 对应 "景"，...）

每个汉字占 32 字节，前16字节为上部分，后16为下部分
页寻址模式下，每页8行，汉字16行占2页
每页写入16个字节（每列1字节，共16列）
 *********************************************************************/
void OLED_ShowChinese_16x16(uint8_t page, uint8_t column, uint8_t index) {
    if (page > 6 || column > 111) return;

    uint16_t base_upper = page * 128 + column;        // 上半页起始
    uint16_t base_lower = (page + 1) * 128 + column;  // 下半页起始

    // 写入上半部分（前16字节）
    for (uint8_t i = 0; i < 16; i++) {
        OLED_Buffer[base_upper + i] = Hzk[index][i];
    }
    // 写入下半部分（后16字节）
    for (uint8_t i = 16; i < 32; i++) {
        OLED_Buffer[base_lower + (i - 16)] = Hzk[index][i];
    }
}

/************************************************************
显示一个由多个汉字组成的字符串（自动换行）
page    : 起始页 (0~6)
column  : 起始列 (0~111)
indexes : 汉字索引数组
len     : 要显示的汉字个数
mode    : 0=不换行（截断），1=自动换行
************************************************************/
void OLED_ShowChineseString(uint8_t page, uint8_t column, uint8_t *indexes, uint8_t len, uint8_t mode){
    if (page > 6 || column > 111) return;

    for (uint8_t i = 0; i < len; i++) {
        // 检查是否需要换行
        if (column > 111) {
            if (mode == 1) {
                page += 2;          // 换到下一页（汉字占2页）
                column = 0;
                if (page > 6) break;
            } else {
                break;              // 不换行则截断
            }
        }
        OLED_ShowChinese_16x16(page, column, indexes[i]);
        column += 16;               // 每个汉字宽度16列
    }
}

/***********************************************
在屏幕上显示一张 128×64 的图片（全屏）
img  指向图片数据（1024 字节）的指针
 *************************************************/
void OLED_ShowImage(const unsigned char *img) {
    for (uint16_t i = 0; i < 1024; i++) {
        OLED_Buffer[i] = img[i];
    }
}
#endif


/**
  * @brief  从 W25Q128 读取一个汉字字模，写入 OLED_Buffer 的指定位置
  * @param  page     上半页地址（0~6），下半页自动为 page+1
  * @param  column   起始列（0~111），汉字宽度16列
  * @param  index    汉字在字库中的索引（对应 Hzk 数组顺序）
  * @retval 1=成功，0=失败（读取失败或参数错误）
  */
uint8_t OLED_WriteChineseFromW25Q(uint8_t page, uint8_t column, uint8_t index) {
    if (page > 6 || column > 111) return 0;   // 参数检查

    uint8_t font_data[32];
    // 从 W25Q128 读取字模
    if (!W25Q_LoadCharToBuffer(index, font_data)) {
        return 0;   // 读取失败
    }

    // 计算缓冲区偏移
    uint16_t base_upper = page * 128 + column;
    uint16_t base_lower = (page + 1) * 128 + column;

    // 复制上半部分（16字节）
    for (uint8_t i = 0; i < 16; i++) {
        OLED_Buffer[base_upper + i] = font_data[i];
    }
    // 复制下半部分（16字节）
    for (uint8_t i = 16; i < 32; i++) {
        OLED_Buffer[base_lower + (i - 16)] = font_data[i];
    }

    return 1;
}



//刷新函数
void OLED_Update(void){
	for (uint8_t page = 0; page < 8; page++) {
			// 设置页地址
			OLED_WriteCmd(0xB0 + page);
			// 设置列起始地址为0
			OLED_WriteCmd(0x00);   // 低字节
			OLED_WriteCmd(0x10);   // 高字节

			// 发送该页的128个字节
			uint16_t base = page * 128;
			for (uint16_t col = 0; col < 128; col++) {
					OLED_WriteData(OLED_Buffer[base + col]);
			}
	}
}
