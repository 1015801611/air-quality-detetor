/**
 * @file    hmi_pm25_history.c
 * @brief   PM2.5 ??????? (?????????)
 */

#include <stdio.h>
#include <string.h>
#include "hmi_pm25_history.h"
#include "sys_data.h"
#include "lcd_drv.h"
#include "fonts.h"
#include "hmi_common.h" 
#include <stdlib.h>
/* ==========================================================================
 * ????
 * ========================================================================== */
// [????] ? 1 ????????? 0 ?????????
#define ENABLE_UI_TEST_MODE     0
/* ==========================================================================
 * ???? (????)
 * ========================================================================== */
#define PM2P5_TEXT_POS_X           	    68
#define PM2P5_TEXT_POS_Y        	    41

#define FIRST_LINE_START_POS_X        	45
#define FIRST_LINE_START_POS_Y        	96
#define FIRST_LINE_END_POS_X        	224
#define FIRST_LINE_END_POS_Y        	96
#define LINE_INTERVAL         	        38
#define LINE_COUNT                      7   

#define VER_SCALE_START_POS_X           8
#define VER_SCALE_START_POS_Y           88
#define VER_SCALE_INTERVAL         	    38

#define SIXTY_MINUTE_AGO_TEXT_POS_X     20
#define THRITY_MINUTE_AGO_TEXT_POS_X    110
#define ONE_MINUTE_AGO_TEXT_POS_X       194
#define MINUTE_AGO_TEXT_POS_Y           331 

#define CHART_ZERO_Y                    324 
#define CHART_BAR_WIDTH                 3   

/* ==========================================================================
 * ????
 * ========================================================================== */
#define COL_BG          BLACK
#define COL_GRID        IRONGRAY // ????? (???????????????)
#define COL_AXIS_TEXT   WHITE
#define COL_TITLE       WHITE

/* --- ?????? (????) --- */
static uint16_t _MapValueToY(uint16_t val)
{
    uint16_t y = CHART_ZERO_Y;
    float pixelPerUnit;

    if (val <= 35) {
        pixelPerUnit = 38.0f / 35.0f;
        y = CHART_ZERO_Y - (uint16_t)(val * pixelPerUnit);
    } 
    else if (val <= 75) {
        pixelPerUnit = 38.0f / 40.0f;
        y = 286 - (uint16_t)((val - 35) * pixelPerUnit);
    }
    else if (val <= 115) {
        pixelPerUnit = 38.0f / 40.0f;
        y = 248 - (uint16_t)((val - 75) * pixelPerUnit);
    }
    else if (val <= 150) {
        pixelPerUnit = 38.0f / 35.0f;
        y = 210 - (uint16_t)((val - 115) * pixelPerUnit);
    }
    else if (val <= 250) {
        pixelPerUnit = 38.0f / 100.0f;
        y = 172 - (uint16_t)((val - 150) * pixelPerUnit);
    }
    else {
        if (val > 999) val = 999;
        pixelPerUnit = 38.0f / 749.0f;
        y = 134 - (uint16_t)((val - 250) * pixelPerUnit);
    }
    return y;
}

static uint16_t _GetBarColor(uint16_t val)
{
    if (val <= 35)  return GREEN;
    if (val <= 75)  return YELLOW;
    if (val <= 115) return ORANGE;
    if (val <= 150) return RED;
    if (val <= 250) return PURPLE;
    return BROWN; 
}

/* ==========================================================================
 * API ??
 * ========================================================================== */

void DisplayPm25HistoryPage_Init(void)
{
    // 1. ??
    LcdArea_t full = {0, 0, LCD_PIXEL_WIDTH-1, LCD_PIXEL_HEIGHT-1};
    LcdFillPureColor(&full, COL_BG);
    
    DisplayStatusBar_Init();

    // 2. ????
    LcdDrawString(PM2P5_TEXT_POS_X, PM2P5_TEXT_POS_Y, "PM2.5", COL_TITLE, COL_BG, &g_fontAscii8x16);
    LcdDrawChinese(PM2P5_TEXT_POS_X + 40, PM2P5_TEXT_POS_Y, COL_TITLE, COL_BG, &g_fontChineseHistory16x16);

    // 3. ?????? (????? Update ????????????)
    const uint16_t scaleVals[] = {999, 250, 150, 115, 75, 35, 0};
    
    for (int i = 0; i < LINE_COUNT; i++)
    {
        uint16_t yLine = FIRST_LINE_START_POS_Y + (i * LINE_INTERVAL);
        
        // ???????
        char buf[8];
        sprintf(buf, "%d", scaleVals[i]);
        LcdDrawString(VER_SCALE_START_POS_X, yLine - 8, buf, COL_AXIS_TEXT, COL_BG, &g_fontAscii8x16);
    }

    // 4. ?? X ???
    LcdDrawString(SIXTY_MINUTE_AGO_TEXT_POS_X, MINUTE_AGO_TEXT_POS_Y, "60", COL_AXIS_TEXT, COL_BG, &g_fontAscii8x16);
    LcdDrawChinese(SIXTY_MINUTE_AGO_TEXT_POS_X + 16, MINUTE_AGO_TEXT_POS_Y+2, COL_AXIS_TEXT, COL_BG, &g_fontChineseMinuteAgo12x12);

    LcdDrawString(THRITY_MINUTE_AGO_TEXT_POS_X, MINUTE_AGO_TEXT_POS_Y, "30", COL_AXIS_TEXT, COL_BG, &g_fontAscii8x16);
    LcdDrawChinese(THRITY_MINUTE_AGO_TEXT_POS_X + 16, MINUTE_AGO_TEXT_POS_Y+2, COL_AXIS_TEXT, COL_BG, &g_fontChineseMinuteAgo12x12);

    LcdDrawString(ONE_MINUTE_AGO_TEXT_POS_X, MINUTE_AGO_TEXT_POS_Y, "1", COL_AXIS_TEXT, COL_BG, &g_fontAscii8x16);
    LcdDrawChinese(ONE_MINUTE_AGO_TEXT_POS_X + 8, MINUTE_AGO_TEXT_POS_Y+2, COL_AXIS_TEXT, COL_BG, &g_fontChineseMinuteAgo12x12);

    // 5. ????
    DisplayPm25HistoryPage_Update();
}

void DisplayPm25HistoryPage_Update(void)
{
    // 1. ??????
    Pm25HistoryData_t history[60];
    uint8_t count = SysData_Get_PmHistory(history, 60);
    #if ENABLE_UI_TEST_MODE
    // --- [????] ?????????? ---
    count = 60;
    static uint16_t offset = 0; 
    offset++; // ??????
    
    for (int i = 0; i < 60; i++)
    {
        // ?? 0~200 ?????????
        // ??????????????
        history[i].pm2p5Conc = (rand() % 50) + 30; 
        
        // ??????????????
        if (i % 15 == 0) history[i].pm2p5Conc += 100;
    }
#else
    // --- [????] ??????? ---
    count = SysData_Get_PmHistory(history, 60);
#endif
    if (count == 0) return; 

    // 2. ?????
    for (int i = 0; i < count; i++)
    {
        // ????? 3px??? 60 ????? 180px
        uint16_t x = FIRST_LINE_END_POS_X - (count - i) * CHART_BAR_WIDTH;
        
        if (x < FIRST_LINE_START_POS_X) continue;

        uint16_t val = history[i].pm2p5Conc;
        uint16_t yTop = _MapValueToY(val);
        uint16_t color = _GetBarColor(val);

        // --- ???? ---
        LcdArea_t barArea;
        barArea.x1 = x;
        // [????] ??? -1 (?3px)????? -2 (?2px)???1px??
        barArea.x2 = x + CHART_BAR_WIDTH - 2; 
        barArea.y1 = yTop;
        barArea.y2 = CHART_ZERO_Y - 1; 
        LcdFillPureColor(&barArea, color);

        // --- ?????? ---
        if (yTop > FIRST_LINE_START_POS_Y) 
        {
            LcdArea_t clearArea;
            clearArea.x1 = x;
            // [????] ????????????????????????
            clearArea.x2 = x + CHART_BAR_WIDTH - 2; 
            clearArea.y1 = FIRST_LINE_START_POS_Y; 
            clearArea.y2 = yTop - 1;
            LcdFillPureColor(&clearArea, COL_BG);
        }
        
        // [??] ???????? (??????????????)
        // ?? x+2 ???
        LcdArea_t gapArea;
        gapArea.x1 = x + CHART_BAR_WIDTH - 1;
        gapArea.x2 = x + CHART_BAR_WIDTH - 1;
        gapArea.y1 = FIRST_LINE_START_POS_Y;
        gapArea.y2 = CHART_ZERO_Y - 1;
        LcdFillPureColor(&gapArea, COL_BG);
    }

    // 3. ????? (Painter's Algorithm)
    for (int i = 0; i < LINE_COUNT; i++)
    {
        uint16_t yLine = FIRST_LINE_START_POS_Y + (i * LINE_INTERVAL);
        LcdArea_t line = {FIRST_LINE_START_POS_X, yLine, FIRST_LINE_END_POS_X, yLine};
        LcdFillPureColor(&line, COL_GRID); 
    }
    
    DisplayStatusBar_Update();
}