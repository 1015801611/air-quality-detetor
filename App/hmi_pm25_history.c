#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "key_drv.h"
#include "systick.h"
#include "delay.h"
#include "lcd_drv.h"
#include "RTT_Debug.h"
#include "hmi_common.h"

extern AsciiFontDesc_t g_fontAscii8x16;
extern ChineseFontDesc_t g_fontChineseHistory16x16;
extern ChineseFontDesc_t g_fontChineseMinuteAgo12x12;

#define PM2P5_TEXT_POS_X           	    68
#define PM2P5_TEXT_POS_Y        	    41

#define FIRST_LINE_START_POS_X        	45
#define FIRST_LINE_START_POS_Y        	96
#define FIRST_LINE_END_POS_X        	224
#define FIRST_LINE_END_POS_Y        	96
#define LINE_INTERVAL         	        38

#define VER_SCALE_START_POS_X           8
#define VER_SCALE_START_POS_Y           83
#define VER_SCALE_INTERVAL         	    38

#define SIXTY_MINUTE_AGO_TEXT_POS_X     20
#define THRITY_MINUTE_AGO_TEXT_POS_X    110
#define ONE_MINUTE_AGO_TEXT_POS_X       194
#define MINUTE_AGO_TEXT_POS_X           331

#define FIRST_HISTORY_LINE_POS_X        FIRST_LINE_END_POS_X
#define FIRST_HISTORY_LINE_POS_Y        324

#define DISPLAY_HISTORY_PERIOD          10000 // µ¥Î»ms
#define PM25_LEVEL_NUM_MAX              6 

static void DisplayPmHistory(void)
{

}

void DisplayPm25HistoryPage(void)
{
	DisplayStatusBar();
	DisplayPmHistory();
}
