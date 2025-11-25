/**
 * @file    hmi_common.c
 * @brief   [View层] 状态栏实现 (日期+时间+动态WiFi+电池)
 * @author  Brav
 * @date    2025-11-25
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "gd32f30x.h" // 根据你的工程结构引用
#include "lcd_drv.h"
#include "hmi_common.h"
#include "sys_data.h"   
#include "picture.h"    
#include "fonts.h"      

/* ==========================================================================
 * 布局配置
 * ========================================================================== */
#define STATUS_BAR_HEIGHT       29
#define STATUS_BAR_COLOR_BG     BLACK
#define STATUS_BAR_COLOR_TEXT   WHITE
#define STATUS_BAR_COLOR_LINE   IRONGRAY

// --- 坐标定义 ---
#define TIME_POS_X              8
#define TIME_POS_Y              9

#define WIFI_POS_X              170
#define WIFI_POS_Y              8

#define BAT_POS_X               207
#define BAT_POS_Y               8

/* ==========================================================================
 * 静态缓存 (用于防闪烁)
 * ========================================================================== */
static uint8_t        s_lastBatLevel  = 255;
static uint8_t        s_lastMin       = 255;
// [修复] 使用强制类型转换消除警告
static SysWifiState_t s_lastWifiState = (SysWifiState_t)0xFF;

/* ==========================================================================
 * API 实现
 * ========================================================================== */

void DisplayStatusBar_Init(void)
{
    // 1. 重置缓存，确保 Update 时强制重绘所有元素
    s_lastBatLevel  = 255;
    s_lastMin       = 255;
    // [修复] 使用强制类型转换消除警告
    s_lastWifiState = (SysWifiState_t)0xFF;

    // 2. 清除状态栏背景 (0 ~ 29 行)
    LcdArea_t bgArea = {0, 0, LCD_PIXEL_WIDTH - 1, STATUS_BAR_HEIGHT - 1};
    LcdFillPureColor(&bgArea, STATUS_BAR_COLOR_BG);

    // 3. 绘制底部分割线
    LcdArea_t lineArea = {0, STATUS_BAR_HEIGHT, LCD_PIXEL_WIDTH - 1, STATUS_BAR_HEIGHT};
    LcdFillPureColor(&lineArea, STATUS_BAR_COLOR_LINE); 
    
    // 4. 立即执行一次全量刷新
    DisplayStatusBar_Update();
}

void DisplayStatusBar_Update(void)
{
    // --------------------------------------------------------
    // 1. 日期与时间刷新 (MM/DD HH:MM)
    // --------------------------------------------------------
    RtcTime_t now;
    SysData_Get_Time(&now);
    
    if (now.minute != s_lastMin) 
    {
        char timeBuf[24];
        // 格式化字符串: 11/25 12:30
        // 依赖 rtc_drv.h 中的 month, day, hour, minute
        sprintf(timeBuf, "%02d/%02d %02d:%02d", now.month, now.day, now.hour, now.minute);
        
        // 计算清除区域 (防止数字宽度变化导致残留)
        // 8x16字体，11个字符宽约88px，留足余量设为100px
        LcdArea_t clearArea = {TIME_POS_X, TIME_POS_Y, TIME_POS_X + 100, TIME_POS_Y + 16};
        LcdFillPureColor(&clearArea, STATUS_BAR_COLOR_BG);

        // 绘制新时间
        LcdDrawString(TIME_POS_X, TIME_POS_Y, timeBuf, STATUS_BAR_COLOR_TEXT, STATUS_BAR_COLOR_BG, &g_fontAscii8x16);
        
        s_lastMin = now.minute;
    }

    // --------------------------------------------------------
    // 2. WiFi 状态图标刷新
    // --------------------------------------------------------
    SysWifiState_t curWifiState = SysData_Get_WifiState();

    if (curWifiState != s_lastWifiState)
    {
        // 先清除旧图标区域 (虽然DrawPicture通常是覆盖，但为了保险)
        // WiFi图标宽24，高16
        LcdArea_t wifiClear = {WIFI_POS_X, WIFI_POS_Y, WIFI_POS_X + 24 - 1, WIFI_POS_Y + 16 - 1};
        LcdFillPureColor(&wifiClear, STATUS_BAR_COLOR_BG);

        switch (curWifiState)
        {
            case SYS_WIFI_CONNECTED:
                LcdDrawPicture(WIFI_POS_X, WIFI_POS_Y, WHITE, STATUS_BAR_COLOR_BG, &g_wifiConnectedPicDesc);
                break;
                
            case SYS_WIFI_DISCONNECTED:
                LcdDrawPicture(WIFI_POS_X, WIFI_POS_Y, WHITE, STATUS_BAR_COLOR_BG, &g_wifiDisconnectedPicDesc);
                break;
                
            case SYS_WIFI_CONNECTING:
                // 连接中显示灰色图标 (或闪烁，此处简化为灰色)
                LcdDrawPicture(WIFI_POS_X, WIFI_POS_Y, GRAY, STATUS_BAR_COLOR_BG, &g_wifiConnectedPicDesc);
                break;
                
            default:
                // 错误状态显示断开
                LcdDrawPicture(WIFI_POS_X, WIFI_POS_Y, RED, STATUS_BAR_COLOR_BG, &g_wifiDisconnectedPicDesc);
                break;
        }
        s_lastWifiState = curWifiState;
    }

    // --------------------------------------------------------
    // 3. 电池电量刷新
    // --------------------------------------------------------
    uint16_t volt;
    uint8_t level;
    BatteryState_t batState;
    
    SysData_Get_BatData(&volt, &level, &batState);
    if (level > 4) level = 4; // 防止数组越界

    if (level != s_lastBatLevel)
    {
        // 直接绘制覆盖即可，图标是不透明的
        LcdDrawPicture(BAT_POS_X, BAT_POS_Y, WHITE, STATUS_BAR_COLOR_BG, &g_batPercentPicsDesc[level]);
        s_lastBatLevel = level;
    }
}