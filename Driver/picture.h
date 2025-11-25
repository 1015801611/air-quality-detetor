/**
 * @file    picture.h
 * @brief   图片资源声明
 */
#ifndef _PICTURE_H_
#define _PICTURE_H_

#include <stdint.h>
#include <stdbool.h>

typedef struct
{
	const uint8_t *picture;
	uint16_t width;
	uint16_t height;
} PictureDesc_t;

/* --- 外部声明 --- */
extern PictureDesc_t g_wifiConnectedPicDesc;
extern PictureDesc_t g_wifiDisconnectedPicDesc;
extern PictureDesc_t g_batPercentPicsDesc[]; // 数组

extern PictureDesc_t g_tempIconPicDesc;
extern PictureDesc_t g_humiIconPicDesc;
extern PictureDesc_t g_centigradeIconPicDesc;
extern PictureDesc_t g_PercentSignIconPicDesc;
extern PictureDesc_t g_circle14x14PicDesc;

extern PictureDesc_t g_pmNumPicsDesc[];      // 数组
extern PictureDesc_t g_pmUnitPicDesc;

#endif




