#include "w25q_resource.h"
#include "w25q128.h"
#include "oled.h"
#include <string.h>

// ---------- 私有辅助函数 ----------

// 擦除指定地址范围的所有扇区（按4KB对齐）
static void _erase_range(uint32_t start_addr, uint32_t size) {
    if (size == 0) return;
    uint32_t end_addr = start_addr + size - 1;
    // 起始扇区地址（向下对齐到4KB）
    uint32_t sector_start = start_addr & ~(0xFFF);
    // 结束扇区地址（向上对齐到4KB）
    uint32_t sector_end = end_addr & ~(0xFFF);
    if ((end_addr & 0xFFF) != 0) {
        sector_end += 0x1000;   // 如果结束地址不在扇区边界，补全
    }
    for (uint32_t addr = sector_start; addr < sector_end; addr += 0x1000) {
        sector_erase(addr);
    }
}

// ---------- 公共函数 ----------

int32_t W25Q_WriteResources(const ResourceItem_t *pResources, uint32_t count) {
    if (!pResources || count == 0) return -1;

    // 1. 擦除整个图片区（64KB）和字库区（1MB）
    // 注意：图片区 0x000000 ~ 0x00FFFF，字库区 0x010000 ~ 0x10FFFF
    _erase_range(RES_IMAGE_BASE, RES_IMAGE_MAX_COUNT * RES_IMAGE_SIZE);
    _erase_range(RES_FONT_BASE, RES_FONT_MAX_CHARS * RES_FONT_CHAR_SIZE);

    // 2. 遍历资源表，逐个写入
    uint32_t total_written = 0;
    for (uint32_t i = 0; i < count; i++) {
        const ResourceItem_t *res = &pResources[i];
        if (!res->data || res->size == 0) continue;

        // 检查地址合法性（确保在资源分区内）
        if ( res->w25q_addr + res->size > RES_FONT_BASE + RES_FONT_MAX_CHARS * RES_FONT_CHAR_SIZE) {
            // 超出资源分区范围
            return -1;
        }

        // 写入数据（使用跨页写入函数）
        int written = w25q128_write_plus((char*)res->data, res->size, res->w25q_addr);
        if (written != (int)res->size) {
            return -1;   // 写入失败
        }
        total_written += written;
    }

    return total_written;
}

int32_t W25Q_ReadResource(uint32_t w25q_addr, uint8_t *buffer, uint32_t size) {
    if (!buffer || size == 0) return -1;
    // 简单范围检查（防止读取越界到系统区）,该函数只能读取资源区的数据
    if ( w25q_addr + size > RES_FONT_BASE + RES_FONT_MAX_CHARS * RES_FONT_CHAR_SIZE) {
        return -1;
    }
    return w25q128_read((char*)buffer, size, w25q_addr);
}


//将数据读出来之后写在屏幕上
void W25Q_DisplayImage(uint8_t image_index) {
    if (image_index >= RES_IMAGE_MAX_COUNT) return;

    uint32_t addr = RES_IMAGE_BASE + image_index * RES_IMAGE_SIZE;
    uint8_t buffer[128];   // 每页 128 字节缓存

    for (uint8_t page = 0; page < 8; page++) {
        OLED_WriteCmd(0xB0 + page);
        OLED_WriteCmd(0x00);
        OLED_WriteCmd(0x10);

        // 从 W25Q128 读取该页数据
        w25q128_read((char*)buffer, 128, addr + page * 128);

        // 发送给 OLED
        for (uint16_t col = 0; col < 128; col++) {
            OLED_WriteData(buffer[col]);
        }
    }
}

//将第几个字读取出来写到屏幕上
void W25Q_DisplayChinese(uint32_t char_index, uint8_t page, uint8_t column) {
    if (page > 6 || column > 111) return;

    uint32_t addr = RES_FONT_BASE + char_index * RES_FONT_CHAR_SIZE;
    uint8_t font_data[32];

    // 读取 32 字节字模
    w25q128_read((char*)font_data, 32, addr);

    // ---- 上半部分（前16字节） ----
    OLED_WriteCmd(0xB0 + page);
    OLED_WriteCmd(0x00 + (column & 0x0F));
    OLED_WriteCmd(0x10 + ((column >> 4) & 0x0F));
    for (uint8_t i = 0; i < 16; i++) {
        OLED_WriteData(font_data[i]);
    }

    // ---- 下半部分（后16字节） ----
    OLED_WriteCmd(0xB0 + page + 1);
    OLED_WriteCmd(0x00 + (column & 0x0F));
    OLED_WriteCmd(0x10 + ((column >> 4) & 0x0F));
    for (uint8_t i = 16; i < 32; i++) {
        OLED_WriteData(font_data[i]);
    }
}



//只读将数据读出来
bool W25Q_LoadImageToBuffer(uint8_t image_index, uint8_t *buffer) {
    if (image_index >= RES_IMAGE_MAX_COUNT || !buffer) return false;

    uint32_t addr = RES_IMAGE_BASE + image_index * RES_IMAGE_SIZE;
    int ret = w25q128_read((char*)buffer, RES_IMAGE_SIZE, addr);
    return (ret == RES_IMAGE_SIZE);
}

bool W25Q_LoadCharToBuffer(uint32_t char_index, uint8_t *buffer) {
    if (!buffer) return false;

    uint32_t addr = RES_FONT_BASE + char_index * RES_FONT_CHAR_SIZE;
    int ret = w25q128_read((char*)buffer, RES_FONT_CHAR_SIZE, addr);
    return (ret == RES_FONT_CHAR_SIZE);
}
