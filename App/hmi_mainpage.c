/**
 * @file    hmi_mainpage.c
 * @brief   [View层] 主页绘制 (Match Black UI Design & Fix Text Residue)
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h> 
#include "lcd_drv.h"
#include "hmi_common.h" 
#include "sys_data.h"   
#include "picture.h"    
#include "fonts.h"      
#include "hmi_mainpage.h"

/* ============================================================
 * 坐标布局定义 (匹配黑色UI设计)
 * ============================================================ */

// --- 温湿度行 (y=45) ---
#define TEMP_ICON_POS_X         30
#define TEMP_ICON_POS_Y         45
#define TEMP_VAL_POS_X          60
#define TEMP_VAL_POS_Y          43
#define CENTIGRADE_ICON_POS_X   105
#define CENTIGRADE_ICON_POS_Y   48

#define HUMI_ICON_POS_X         135
#define HUMI_ICON_POS_Y         45
#define HUMI_VAL_POS_X          165
#define HUMI_VAL_POS_Y          43
#define PERCENTSIGN_ICON_POS_X  210
#define PERCENTSIGN_ICON_POS_Y  48

// --- PM2.5 标签行 (y=90) ---
#define PM25_LABEL_X            85
#define PM25_LABEL_Y            90
// "优/良" 文字 (PM2.5标签右侧)
#define PM25_AQI_TEXT_X         145
#define PM25_AQI_TEXT_Y         90

// --- PM2.5 大数值 (y=130) ---
#define PM25_VALUE_POS_Y        130
#define PM25_VALUE_CENTER_X     120 // 屏幕中心X
#define PM25_VALUE_AREA_W       192 // 3个大字宽
#define PM25_VALUE_AREA_H       128

// --- 底部图例 (y=280~) ---
#define LEGEND_COL1_X           30
#define LEGEND_COL2_X           140
#define LEGEND_ROW1_Y           280
#define LEGEND_ROW2_Y           320
#define LEGEND_ROW3_Y           360
#define DOT_SIZE                10

/* --- 静态缓存 --- */
static float s_lastTemp = -999.0f;
static float s_lastHumi = -999.0f;
static int   s_lastPm25 = -1;
static SysSensorState_t s_lastStateSht = SENSOR_STATE_BUSY;
static SysSensorState_t s_lastStatePm  = SENSOR_STATE_BUSY;

/* 辅助：画彩色圆点 */
static void _DrawDot(uint16_t x, uint16_t y, uint16_t color)
{
    LcdArea_t area;
    area.x1 = x; area.y1 = y;
    area.x2 = x + DOT_SIZE; area.y2 = y + DOT_SIZE;
    LcdFillPureColor(&area, color);
}

/* ============================================================
 * 1. 静态初始化
 * ============================================================ */
void DisplayMainpage_Init(void)
{
    s_lastTemp = -999.0f;
    s_lastHumi = -999.0f;
    s_lastPm25 = -1;
    s_lastStateSht = SENSOR_STATE_BUSY;
    s_lastStatePm  = SENSOR_STATE_BUSY;

    DisplayStatusBar_Init(); 

    // 1. 温湿度图标 (白色)
    LcdDrawPicture(TEMP_ICON_POS_X, TEMP_ICON_POS_Y, WHITE, BLACK, &g_tempIconPicDesc);
    LcdDrawPicture(CENTIGRADE_ICON_POS_X, CENTIGRADE_ICON_POS_Y, WHITE, BLACK, &g_centigradeIconPicDesc);
    LcdDrawPicture(HUMI_ICON_POS_X, HUMI_ICON_POS_Y, WHITE, BLACK, &g_humiIconPicDesc);
    LcdDrawPicture(PERCENTSIGN_ICON_POS_X, PERCENTSIGN_ICON_POS_Y, WHITE, BLACK, &g_PercentSignIconPicDesc);
    
    // 2. PM2.5 标签
    LcdDrawString(PM25_LABEL_X, PM25_LABEL_Y, "PM2.5", WHITE, BLACK, &g_fontAscii10x20);

    // 3. 底部图例
    _DrawDot(LEGEND_COL1_X, LEGEND_ROW1_Y, GREEN);
    LcdDrawChinese(LEGEND_COL1_X + 18, LEGEND_ROW1_Y - 3, WHITE, BLACK, &g_fontChineseAirQuality16x16[0]);
    _DrawDot(LEGEND_COL2_X, LEGEND_ROW1_Y, YELLOW);
    LcdDrawChinese(LEGEND_COL2_X + 18, LEGEND_ROW1_Y - 3, WHITE, BLACK, &g_fontChineseAirQuality16x16[1]);
    _DrawDot(LEGEND_COL1_X, LEGEND_ROW2_Y, ORANGE);
    LcdDrawChinese(LEGEND_COL1_X + 18, LEGEND_ROW2_Y - 3, WHITE, BLACK, &g_fontChineseAirQuality16x16[2]);
    _DrawDot(LEGEND_COL2_X, LEGEND_ROW2_Y, RED);
    LcdDrawChinese(LEGEND_COL2_X + 18, LEGEND_ROW2_Y - 3, WHITE, BLACK, &g_fontChineseAirQuality16x16[3]);
    _DrawDot(LEGEND_COL1_X, LEGEND_ROW3_Y, PURPLE);
    LcdDrawChinese(LEGEND_COL1_X + 18, LEGEND_ROW3_Y - 3, WHITE, BLACK, &g_fontChineseAirQuality16x16[4]);
    _DrawDot(LEGEND_COL2_X, LEGEND_ROW3_Y, BROWN);
    LcdDrawChinese(LEGEND_COL2_X + 18, LEGEND_ROW3_Y - 3, WHITE, BLACK, &g_fontChineseAirQuality16x16[5]);

    // 4. 初始占位符
    LcdDrawString(TEMP_VAL_POS_X, TEMP_VAL_POS_Y, " --.-", WHITE, BLACK, &g_fontAscii10x20);
    LcdDrawString(HUMI_VAL_POS_X, HUMI_VAL_POS_Y, " --.-", WHITE, BLACK, &g_fontAscii10x20);
}

/* ============================================================
 * 2. 动态更新
 * ============================================================ */

static void _UpdateTempHumi(void)
{
    float temp, humi;
    SysSensorState_t state;
    char buf[16];
    
    SysData_Get_SHT20_Data(&temp, &humi, &state);

    if (state == s_lastStateSht && 
        (int)(temp*10) == (int)(s_lastTemp*10) && 
        (int)(humi*10) == (int)(s_lastHumi*10))
    {
        return; 
    }

    s_lastStateSht = state;
    s_lastTemp = temp;
    s_lastHumi = humi;

    if (state == SENSOR_STATE_OK)
    {
        sprintf(buf, "%4.1f", temp);
        LcdDrawString(TEMP_VAL_POS_X, TEMP_VAL_POS_Y, buf, WHITE, BLACK, &g_fontAscii10x20);

        sprintf(buf, "%4.1f", humi);
        LcdDrawString(HUMI_VAL_POS_X, HUMI_VAL_POS_Y, buf, WHITE, BLACK, &g_fontAscii10x20);
    }
    else
    {
        LcdDrawString(TEMP_VAL_POS_X, TEMP_VAL_POS_Y, "Err ", RED, BLACK, &g_fontAscii10x20);
        LcdDrawString(HUMI_VAL_POS_X, HUMI_VAL_POS_Y, "Err ", RED, BLACK, &g_fontAscii10x20);
    }
}

static void _UpdatePm25(void)
{
    uint16_t pm25Val;
    SysSensorState_t state;
    char buf[16];
    uint16_t aqiColor = GREEN;
    uint8_t aqiIndex = 0;

    SysData_Get_PM25(&pm25Val, &state);

    // 缓存检查
    if (state == s_lastStatePm && pm25Val == s_lastPm25)
    {
        return;
    }
    
    s_lastStatePm = state;
    s_lastPm25 = pm25Val;

    // --- 1. 无论什么状态，先清除 AQI 文字区域 ---
    // 这解决了 ERR 状态下残留 "优" 的问题
    LcdArea_t clearText;
    clearText.x1 = PM25_AQI_TEXT_X; clearText.y1 = PM25_AQI_TEXT_Y;
    clearText.x2 = PM25_AQI_TEXT_X + 48; clearText.y2 = PM25_AQI_TEXT_Y + 16;
    LcdFillPureColor(&clearText, BLACK);

    // --- 2. 清除大数值区域 ---
    // 居中对齐需要清除较宽的区域
    LcdArea_t clearArea;
    clearArea.x1 = 24; clearArea.y1 = PM25_VALUE_POS_Y;
    clearArea.x2 = 216; clearArea.y2 = PM25_VALUE_POS_Y + 128;
    LcdFillPureColor(&clearArea, BLACK);

    // 计算颜色
    if (pm25Val <= 35)       { aqiColor = GREEN;  aqiIndex = 0; } 
    else if (pm25Val <= 75)  { aqiColor = YELLOW; aqiIndex = 1; } 
    else if (pm25Val <= 115) { aqiColor = ORANGE; aqiIndex = 2; } 
    else if (pm25Val <= 150) { aqiColor = RED;    aqiIndex = 3; } 
    else if (pm25Val <= 250) { aqiColor = PURPLE; aqiIndex = 4; } 
    else                     { aqiColor = BROWN;  aqiIndex = 5; } 

    if (state == SENSOR_STATE_OK)
    {
        // 画数值 (绿色大字，居中)
        sprintf(buf, "%d", pm25Val); 
        
        // 简单计算居中: 屏幕中心 - (字符数 * 字体宽 / 2)
        // 字体宽64
        int len = strlen(buf);
        uint16_t startX = PM25_VALUE_CENTER_X - (len * 64 / 2);
        
        // 数值
        LcdDrawString(startX, PM25_VALUE_POS_Y, buf, aqiColor, BLACK, &g_fontAscii64x128);
        
        // AQI 评价 (如 "优")
        LcdDrawChinese(PM25_AQI_TEXT_X, PM25_AQI_TEXT_Y, WHITE, BLACK, &g_fontChineseAirQuality16x16[aqiIndex]);
    }
    else if (state == SENSOR_STATE_BUSY || state == 0 /*WARMING_UP*/)
    {
        // 预热
        LcdDrawString(PM25_VALUE_CENTER_X - 35, PM25_VALUE_POS_Y + 50, "WAITING", BLUE, BLACK, &g_fontAscii10x20);
    }
    else
    {
        // 错误
        LcdDrawString(PM25_VALUE_CENTER_X - 25, PM25_VALUE_POS_Y + 50, "ERROR", RED, BLACK, &g_fontAscii10x20);
    }
}

void DisplayMainpage_Update(void)
{
    DisplayStatusBar_Update(); 
    _UpdateTempHumi();
    _UpdatePm25();
}