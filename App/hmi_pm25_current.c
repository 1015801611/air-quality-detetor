#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "key_drv.h"
#include "systick.h"
#include "delay.h"
#include "lcd_drv.h"
#include "RTT_Debug.h"
#include "hmi_common.h"

extern AsciiFontDesc_t g_fontAscii10x20;
extern AsciiFontDesc_t g_fontAscii30x60;
extern PictureDesc_t g_pmNumPicsDesc[];
extern PictureDesc_t g_pmUnitPicDesc;

#define PM_CONC_VALUE_DIGIT_MAX     3

#define PM1P0_TEXT_POS_X        	38      // “PM1.0”字符X轴起始坐标
#define PM1P0_TEXT_POS_Y        	103     // ”PM1.0”字符Y轴起始坐标
#define PM10_TEXT_POS_X         	160     // “PM10”字符X轴起始坐标
#define PM10_TEXT_POS_Y         	103     // “PM10”字符Y轴起始坐标

#define PM1P0_VALUE_POS_X       	12      // PM1.0浓度数据X轴起始坐标
#define PM1P0_VALUE_POS_Y       	43      // PM1.0浓度数据Y轴起始坐标
#define PM10_VALUE_POS_X        	132     // PM10浓度数据X轴起始坐标
#define PM10_VALUE_POS_Y        	43      // PM10浓度数据Y轴起始坐标

#define PM_NUM_AREA_START_POS_Y  	135     // 颗粒物个数显示区域的起始Y轴坐标
#define PM_NUM_EACH_AREA_HEIGHT     44      // 颗粒物个数每行的高度
#define PM_NUM_TO_DISP_MAX          6       // 颗粒物个数数据对应字符的最大长度
#define PM_NUM_TEXT_START_POS_X  	10      // “>0.3微米”图片的起始X轴坐标
#define PM_NUM_UNIT_START_POS_X  	194     // “个/L”图片的起始X轴坐标
#define PM_NUM_LINE_TEXT_OFFSET  	14      // 上面两个图片在每行的Y轴偏移量
#define PM_NUM_VAL_POS_X  	        130     // 颗粒物个数数据在X轴最左侧的坐标，需要右对齐显示

#define PM_NUM_VALUE_DIGIT_MAX      6       // pm2.5传感器输出的颗粒物个数是 个/0.1L，为了方便显示，*10，最大就是655350


static void DisplayPmAllInfo(void)
{	

}

void DisplayPm25CurrentPage(void)
{
	DisplayStatusBar();
	DisplayPmAllInfo();
}
