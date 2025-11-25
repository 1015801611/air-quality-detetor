/**
 * @file    task_ui.c
 * @brief   [App层] UI 任务控制器 (Dark Mode)
 */

#include "task_ui.h"
#include "sys_data.h"
#include "lcd_drv.h"
#include "hmi_mainpage.h"  
#include "hmi_common.h"    

typedef enum {
    PAGE_MAIN_DASHBOARD = 0,
    PAGE_MAX
} UIPage_t;

static UIPage_t s_currentPage = PAGE_MAIN_DASHBOARD;
static bool s_isFullRefresh = true; 

static void _UI_ClearScreen(uint16_t color)
{
    LcdArea_t area;
    area.x1 = 0; area.y1 = 0;
    area.x2 = LCD_PIXEL_WIDTH - 1; area.y2 = LCD_PIXEL_HEIGHT - 1;
    LcdFillPureColor(&area, color);
}

static void _UI_RenderCurrentPage(void)
{
    if (s_isFullRefresh)
    {
        // [修改] 背景改为黑色，符合需求
        _UI_ClearScreen(BLACK);
        
        switch (s_currentPage)
        {
            case PAGE_MAIN_DASHBOARD:
                DisplayMainpage_Init(); 
                break;
            default:
                DisplayMainpage_Init();
                break;
        }
        s_isFullRefresh = false;
    }

    switch (s_currentPage)
    {
        case PAGE_MAIN_DASHBOARD:
            DisplayMainpage_Update(); 
            break;
        default:
            break;
    }
}

static void _UI_HandleKeyEvents(void)
{
    SysKeyID_t keyId;
    SysKeyEvent_t keyEvt;

    if (SysData_Get_KeyEvent(&keyId, &keyEvt))
    {
        if (keyEvt == KEY_EVT_CLICK)
        {
            s_isFullRefresh = true; 
            SysData_Set_UINeedUpdate(true);
        }
    }
}

void Task_UI_Update(void *arg)
{
    (void)arg; 
    _UI_HandleKeyEvents();
    
    if (SysData_Get_UINeedUpdate())
    {
        _UI_RenderCurrentPage();
    }
}