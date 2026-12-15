#include "NFC.h"
#include "stdint.h"
#include "rc522.h"
#include "usart.h"


u8 ID1[4]={0x83,0x38,0xE7,0xE1};
u8 ID2[4]={0x33,0x1D,0x7D,0x13};
u8 ID3[4]={0xD3,0x16,0x81,0xFA};//D31681FA
u8 ID4[4]={0xC1,0xBF,0xD1,0x1C};//C1BFD11C

int ID_Compare(u8 *ID,u8 *ID_Psw)
{
	u8 i=0;
	for(i=0;i<4;i++)
	{
		if(ID[i]!=ID_Psw[i])
		{
			return 1;
		}
	}
	return 0;
	
}

int ID_Config(void)
{
    char buf[30];   //用于存储ID卡号的数组
    u8 card_id[4];  //将读取的卡ID号放入此数组
    u8 status;
    status = PcdRequest(PICC_REQALL, card_id);// //寻天线区内全部卡ID号
    
    if(status != MI_OK)
    {
        return 0;
    }
    
    if(status == MI_OK)
    {
        if(PcdAnticoll (card_id) == MI_OK)
        {
             sprintf ( buf, "The Card ID is: %02X%02X%02X%02X", card_id [ 0 ], card_id [ 1 ], card_id [ 2 ], card_id [ 3 ] );
             printf("%s\r\n", buf);
             vTaskDelay(pdMS_TO_TICKS(20)); 
            if(ID_Compare(card_id,ID1)==0||ID_Compare(card_id,ID2)==0||ID_Compare(card_id,ID3)==0||ID_Compare(card_id,ID4)==0)
            {
              printf("门禁卡识别成功，已开锁！！\r\n");
							return NFC_STATUS_SUCCESS;   // 合法卡
            }
            else
            {
								printf("陌生人，退退退\r\n");
								return NFC_STATUS_FAIL;      // 非法卡
            }
        }
        else
        {
            printf("读卡失败！！\r\n");
						return NFC_STATUS_NO_CARD;       // 读取失败
        }
    }
    return 0;
}




