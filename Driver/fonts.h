/**
 * @file    fonts.h
 * @brief   字体资源声明
 */
#ifndef _FONTS_H_
#define _FONTS_H_

#include <stdint.h>
#include <stdbool.h>

typedef struct
{
	const uint8_t *bitmap;
	uint16_t width;
	uint16_t height;
	uint16_t charHasBytes;
	bool isJustNum;
} AsciiFontDesc_t;

typedef struct
{
	const uint8_t *bitmap;
	uint16_t width;
	uint16_t height;
	uint16_t charHasBytes;
	uint16_t charNums;
} ChineseFontDesc_t;

/* --- 外部声明 --- */
extern AsciiFontDesc_t g_fontAscii10x20;
extern AsciiFontDesc_t g_fontAscii8x16;
extern AsciiFontDesc_t g_fontAscii64x128;
extern AsciiFontDesc_t g_fontAscii30x60;

extern ChineseFontDesc_t g_fontChineseAirQuality16x16[]; // 数组
extern ChineseFontDesc_t g_fontChineseHistory16x16;
extern ChineseFontDesc_t g_fontChineseMinuteAgo12x12;
extern ChineseFontDesc_t g_fontChineseconnecting24x24;
extern ChineseFontDesc_t g_fontChineseconnectFail24x24;
extern ChineseFontDesc_t g_fontChineseconnectSucess24x24;

#endif