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

#endif
