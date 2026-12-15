#ifndef __W25Q_RESOURCE_H__
#define __W25Q_RESOURCE_H__

#include <stdint.h>//提供了固定宽度、最小宽度、快速宽度和最大宽度的整数类型定义
#include <stdbool.h>//定义布尔类型及相关宏

// ==================== 内存地址规划（与布局一致） ====================
#define RES_IMAGE_BASE          0x000000        // 图片区起始地址
#define RES_IMAGE_SIZE          1024            // 每张图片 1024 字节（128×64/8）
#define RES_IMAGE_MAX_COUNT     64              // 最多 64 张图片（64KB）

#define RES_FONT_BASE           0x010000        // 汉字字库区起始地址（1MB）
#define RES_FONT_CHAR_SIZE      32              // 每个 16×16 汉字 32 字节
#define RES_FONT_MAX_CHARS      32768           // 1MB / 32 = 32768 个汉字

// ==================== 资源类型枚举 ====================
typedef enum {
    RES_TYPE_IMAGE = 0,         // 全屏图片 (1024字节)
    RES_TYPE_FONT_16,           // 16×16 汉字字模 (每个32字节)
    // 可扩展其他类型
} ResourceType_t;

// ==================== 资源描述结构体 ====================
typedef struct {
    const char *name;           // 资源名称（调试用）
    ResourceType_t type;        // 资源类型
    const uint8_t *data;        // 指向 MCU Flash 中的原始数据
    uint32_t size;              // 数据大小（字节）
    uint32_t w25q_addr;         // 在 W25Q128 中的存储起始地址
} ResourceItem_t;

// ==================== 函数声明 ====================

/**
  * @brief  将资源表写入 W25Q128（一次性烧录）
  * @note   会擦除整个图片区和字库区（约 1MB+64KB），然后写入所有资源
  *         此函数仅在首次烧录时调用一次，之后应注释掉
  * @param  pResources  资源表指针
  * @param  count       资源项数量
  * @retval 成功返回写入总字节数，失败返回 -1
  */
int32_t W25Q_WriteResources(const ResourceItem_t *pResources, uint32_t count);

/**
  * @brief  从 W25Q128 读取任意资源数据到缓冲区
  * @param  w25q_addr  读取起始地址
  * @param  buffer     数据缓冲区
  * @param  size       要读取的字节数
  * @retval 实际读取字节数，失败返回 -1
  */
int32_t W25Q_ReadResource(uint32_t w25q_addr, uint8_t *buffer, uint32_t size);

/**
  * @brief  从 W25Q128 显示一张全屏图片（直接写屏）
  * @param  image_index  图片索引（0 ~ RES_IMAGE_MAX_COUNT-1）
  * @note   图片数据必须已通过 W25Q_WriteResources 写入
  *         此函数直接调用 OLED_WriteData，若使用缓冲区，需在之后调用 OLED_Update()
  */
void W25Q_DisplayImage(uint8_t image_index);

/**
  * @brief  从 W25Q128 显示一个 16×16 汉字（直接写屏）
  * @param  char_index  汉字索引（0 表示字库中第一个汉字）
  * @param  page        上半页地址（0~6）
  * @param  column      起始列（0~111）
  * @note   字库数据必须已通过 W25Q_WriteResources 写入
  */
void W25Q_DisplayChinese(uint32_t char_index, uint8_t page, uint8_t column);

/**
  * @brief  从 W25Q128 读取一张图片到缓冲区（不显示）
  * @param  image_index  图片索引
  * @param  buffer       存放图片数据的缓冲区（至少 1024 字节）
  * @retval true 成功，false 失败
  */
bool W25Q_LoadImageToBuffer(uint8_t image_index, uint8_t *buffer);

/**
  * @brief  从 W25Q128 读取一个汉字字模到缓冲区
  * @param  char_index  汉字索引
  * @param  buffer      存放字模的缓冲区（至少 32 字节）
  * @retval true 成功，false 失败
  */
bool W25Q_LoadCharToBuffer(uint32_t char_index, uint8_t *buffer);

#endif
