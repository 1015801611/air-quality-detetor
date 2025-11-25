/**
 * @file    hmi_pm25_current.c
 * @brief   PM2.5 详情页 UI 实现 (适配 lcd_drv)
 * @author  Brav
 * @date    2025-11-25
 */

#include <stdio.h>
#include <string.h>
#include "hmi_pm25_current.h"
#include "sys_data.h"
#include "lcd_drv.h"
#include "fonts.h"
#include "picture.h"
#include "hmi_common.h" 

/* --- 布局宏定义 --- */
#define PM1P0_TEXT_POS_X        38
#define PM1P0_TEXT_POS_Y        103
#define PM10_TEXT_POS_X         160
#define PM10_TEXT_POS_Y         103

#define PM1P0_VALUE_POS_X       12
#define PM1P0_VALUE_POS_Y       43
#define PM10_VALUE_POS_X        132
#define PM10_VALUE_POS_Y        43

#define PM_NUM_AREA_START_Y     135
#define PM_NUM_HEIGHT           44
#define PM_NUM_ICON_X           10
#define PM_NUM_UNIT_X           194
#define PM_NUM_TEXT_OFFSET_Y    14
// 数值右对齐基准线：单位图标X(194) - 间隙(4)
#define PM_NUM_VAL_ALIGN_X      190 

/* --- 颜色定义 --- */
#define COL_BG          BLACK
#define COL_LABEL       WHITE
#define COL_VAL_BIG     GREEN   // 顶部大字颜色
#define COL_VAL_NUM     WHITE   // 列表数字颜色
#define COL_LINE        GRAY    // 分割线颜色

/* --- 静态缓存 (防闪烁) --- */
static Pm25SensorData_t s_lastPmData;
static bool s_isFirstDraw = true;

/* ==========================================================================
 * 内部绘图辅助函数
 * ========================================================================== */

/**
 * @brief 绘制顶部大号浓度值 (30x60字体)
 */
static void _DrawBigVal(uint16_t x, uint16_t y, uint16_t val, uint16_t lastVal)
{
    // 防闪烁
    if (!s_isFirstDraw && val == lastVal) return;

    char buf[8];
    if (val > 999) val = 999;
    snprintf(buf, sizeof(buf), "%d", val);

    // 1. 清除旧区域 (3个字符宽 * 30)
    LcdArea_t area = {x, y, x + (3*30) - 1, y + 60 - 1};
    LcdFillPureColor(&area, COL_BG);

    // 2. 绘制新值 (注意 LcdDrawString 的传参是 字体指针)
    LcdDrawString(x, y, buf, COL_VAL_BIG, COL_BG, &g_fontAscii30x60);
}

/**
 * @brief 绘制颗粒物个数 (右对齐, *10换算)
 */
static void _DrawNumVal(uint8_t row, uint16_t rawVal, uint16_t lastRawVal)
{
    if (!s_isFirstDraw && rawVal == lastRawVal) return;

    // 单位换算：个/0.1L -> 个/L
    uint32_t val = (uint32_t)rawVal * 10;
    
    char buf[12];
    snprintf(buf, sizeof(buf), "%u", val);

    // 计算坐标
    uint16_t yBase = PM_NUM_AREA_START_Y + (row * PM_NUM_HEIGHT);
    uint16_t yText = yBase + PM_NUM_TEXT_OFFSET_Y;
    
    // 右对齐计算 X
    uint16_t strW = strlen(buf) * 10; // fontAscii10x20 宽10
    uint16_t xDraw = PM_NUM_VAL_ALIGN_X - strW;

    // 清除区域 (从左侧安全位置 100 到 单位图标前)
    LcdArea_t area = {100, yText, PM_NUM_UNIT_X - 1, yText + 20 - 1};
    LcdFillPureColor(&area, COL_BG);

    LcdDrawString(xDraw, yText, buf, COL_VAL_NUM, COL_BG, &g_fontAscii10x20);
}

/* ==========================================================================
 * API 实现
 * ========================================================================== */

void DisplayPm25CurrentPage_Init(void)
{
    s_isFirstDraw = true;
    memset(&s_lastPmData, 0xFF, sizeof(s_lastPmData)); // 强制刷新

    

   // [修复报错] 调用 Init 函数绘制静态状态栏（WiFi图标、分割线等）
    DisplayStatusBar_Init();

    // 1. 顶部静态标签
    LcdDrawString(PM1P0_TEXT_POS_X, PM1P0_TEXT_POS_Y, "PM1.0", COL_LABEL, COL_BG, &g_fontAscii10x20);
    LcdDrawString(PM10_TEXT_POS_X,  PM10_TEXT_POS_Y,  "PM10",  COL_LABEL, COL_BG, &g_fontAscii10x20);

    // 2. 列表静态元素
    for(int i=0; i<6; i++) {
        uint16_t yBase = PM_NUM_AREA_START_Y + (i * PM_NUM_HEIGHT);
        uint16_t yIcon = yBase + PM_NUM_TEXT_OFFSET_Y;

        // 分割线 (第一行上方不画)
        if(i > 0) {
            LcdArea_t line = {0, yBase, LCD_PIXEL_WIDTH-1, yBase};
            LcdFillPureColor(&line, COL_LINE); // 用填充代替画线函数
        }

        // 图标与单位 (调用 LcdDrawPicture，注意参数顺序: pictureColor在前)
        // 注意：LcdDrawPicture 的 pictureColor 参数如果是单色图的前景色
        LcdDrawPicture(PM_NUM_ICON_X, yIcon, WHITE, COL_BG, &g_pmNumPicsDesc[i]);
        LcdDrawPicture(PM_NUM_UNIT_X, yIcon, WHITE, COL_BG, &g_pmUnitPicDesc);
    }

    DisplayPm25CurrentPage_Update();
}

void DisplayPm25CurrentPage_Update(void)
{
    Pm25SensorData_t cur;
    SysSensorState_t state;
    SysData_Get_PmFullData(&cur, &state);

    if (state != SENSOR_STATE_OK) {
        // 可选：处理错误状态
    }

    // 1. 顶部大数值
    _DrawBigVal(PM1P0_VALUE_POS_X, PM1P0_VALUE_POS_Y, cur.pm1p0Conc, s_lastPmData.pm1p0Conc);
    _DrawBigVal(PM10_VALUE_POS_X,  PM10_VALUE_POS_Y,  cur.pm10Conc,  s_lastPmData.pm10Conc);

    // 2. 列表数值
    _DrawNumVal(0, cur.pm0p3Num, s_lastPmData.pm0p3Num);
    _DrawNumVal(1, cur.pm0p5Num, s_lastPmData.pm0p5Num);
    _DrawNumVal(2, cur.pm1p0Num, s_lastPmData.pm1p0Num);
    _DrawNumVal(3, cur.pm2p5Num, s_lastPmData.pm2p5Num);
    _DrawNumVal(4, cur.pm5p0Num, s_lastPmData.pm5p0Num);
    _DrawNumVal(5, cur.pm10Num,  s_lastPmData.pm10Num);

    s_lastPmData = cur;
    s_isFirstDraw = false;
    
    // [修复报错] 原 DisplayStatusBar() 改为：
    DisplayStatusBar_Update();
}