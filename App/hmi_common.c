/**
 * @file    hmi_common.c
 * @brief   [View层] 状态栏 (Dark Mode)
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "lcd_drv.h"
#include "hmi_common.h"
#include "sys_data.h"   
#include "picture.h"    
#include "fonts.h"      

#define WIFI_STATE_POS_X      170
#define WIFI_STATE_POS_Y      8
#define BATTERY_STATE_POS_X   207
#define BATTERY_STATE_POS_Y   8
#define TIME_POS_X            8
#define TIME_POS_Y            9

static uint8_t s_lastBatLevel = 255;
static uint8_t s_lastMin = 255;

void DisplayStatusBar_Init(void)
{
    s_lastBatLevel = 255;
    s_lastMin = 255;

    // 分割线 (灰色)
    LcdArea_t area = {0, 29, 239, 29};
    LcdFillPureColor(&area, IRONGRAY); 
    
    // WiFi (白色图标，黑色背景)
    LcdDrawPicture(WIFI_STATE_POS_X, WIFI_STATE_POS_Y, WHITE, BLACK, &g_wifiDisconnectedPicDesc);

    DisplayStatusBar_Update();
}

void DisplayStatusBar_Update(void)
{
    RtcTime_t now;
    SysData_Get_Time(&now);
    
    if (now.minute != s_lastMin) 
    {
        char timeBuf[10];
        sprintf(timeBuf, "%02d:%02d", now.hour, now.minute);
        // [修改] 文字白色，背景黑色
        LcdDrawString(TIME_POS_X, TIME_POS_Y, timeBuf, WHITE, BLACK, &g_fontAscii8x16);
        s_lastMin = now.minute;
    }

    uint16_t volt;
    uint8_t level;
    BatteryState_t state;
    SysData_Get_BatData(&volt, &level, &state);
    if (level > 4) level = 4;

    if (level != s_lastBatLevel)
    {
        // [修改] 电池白色，背景黑色
        LcdDrawPicture(BATTERY_STATE_POS_X, BATTERY_STATE_POS_Y, WHITE, BLACK, &g_batPercentPicsDesc[level]);
        s_lastBatLevel = level;
    }
}