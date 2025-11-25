#include "task_ui.h"
#include "sys_data.h"
#include "lcd_drv.h"
#include "hmi_mainpage.h"
#include "hmi_pm25_current.h"
#include "hmi_pm25_history.h" // [新增]

typedef enum {
    PAGE_MAIN_DASHBOARD = 0,
    PAGE_PM25_DETAIL,
    PAGE_PM25_HISTORY,        // [新增]
    PAGE_MAX
} UIPage_t;

static UIPage_t s_currentPage = PAGE_MAIN_DASHBOARD;
static bool s_isFullRefresh = true;
static bool s_isScreenOn = true; 

static void _UI_RenderCurrentPage(void)
{
    if (!s_isScreenOn) return;

    if (s_isFullRefresh)
    {
        LcdArea_t fullScreen = {0, 0, LCD_PIXEL_WIDTH - 1, LCD_PIXEL_HEIGHT - 1};
        LcdFillPureColor(&fullScreen, BLACK); // 全屏清除
        
        switch (s_currentPage)
        {
            case PAGE_MAIN_DASHBOARD:
                DisplayMainpage_Init(); 
                break;
            case PAGE_PM25_DETAIL:
                DisplayPm25CurrentPage_Init();
                break;
            case PAGE_PM25_HISTORY: // [新增]
                DisplayPm25HistoryPage_Init();
                break;
            default:
                break;
        }
        s_isFullRefresh = false;
    }

    switch (s_currentPage)
    {
        case PAGE_MAIN_DASHBOARD:
            DisplayMainpage_Update(); 
            break;
        case PAGE_PM25_DETAIL:
            DisplayPm25CurrentPage_Update();
            break;
        case PAGE_PM25_HISTORY: // [新增]
            DisplayPm25HistoryPage_Update();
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
        // 1. 熄屏唤醒
        if (!s_isScreenOn)
        {
            if (keyEvt == KEY_EVT_CLICK)
            {
                TurnOnScreen();
                s_isScreenOn = true;
                s_isFullRefresh = true;
                SysData_Set_UINeedUpdate(true);
            }
            return;
        }

        // 2. 亮屏操作
        if (keyEvt == KEY_EVT_CLICK)
        {
            // [单击] 切换页面
            s_currentPage++;
            if (s_currentPage >= PAGE_MAX) s_currentPage = PAGE_MAIN_DASHBOARD;
            
            s_isFullRefresh = true;
            SysData_Set_UINeedUpdate(true);
        }
        else if (keyEvt == KEY_EVT_DOUBLE) // [新增] 双击测试逻辑
        {
            // 获取当前 WiFi 状态并取反
            SysWifiState_t state = SysData_Get_WifiState();
            
            if (state == SYS_WIFI_CONNECTED) {
                SysData_Set_WifiState(SYS_WIFI_DISCONNECTED);
            } else {
                SysData_Set_WifiState(SYS_WIFI_CONNECTED);
            }
            // 注意：SysData_Set_WifiState 内部会自动触发 SysData_Set_UINeedUpdate(true)
        }
        else if (keyEvt == KEY_EVT_LONG_PRESS)
        {
            // [长按] 熄屏
            TurnOffScreen();
            s_isScreenOn = false;
        }
    }
}

void Task_UI_Update(void *arg)
{
    (void)arg; 
    _UI_HandleKeyEvents();
    
    if (SysData_Get_UINeedUpdate() || s_isFullRefresh)
    {
        _UI_RenderCurrentPage();
    }
}