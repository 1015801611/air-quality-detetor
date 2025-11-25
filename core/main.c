/**
 * @file      main.c
 * @brief     Main application entry point with LCD Self-Test.
 * @version   1.3
 * @date      2025-11-24
 */

#include <stdio.h>
#include "gd32f30x.h"
#include "systick.h"
#include "sys_scheduler.h"
#include "sys_data.h"
#include "RTT_Debug.h"
#include "delay.h"        // [必须] 包含延时模块头文件

// --- 引入驱动和任务头文件 ---
#include "rtc_drv.h"
#include "PM2.5_drv.h"
#include "battery_drv.h"
#include "sht20.h"
#include "lcd_drv.h"      
#include "task_key.h"
#include "task_sensor.h"
#include "task_sys.h"
#include "task_ui.h"

/*==================================================================================================
* MAIN FUNCTION
==================================================================================================*/

int main(void)
{
    // --- 1. 系统基础初始化 ---
    // [关键步骤 1] 初始化 DWT 延时单元
    // 如果不调用这个，Delay_Ms 会失效，导致 LCD 白屏
    Delay_Init();           
    
    Systick_Init();         
    SEGGER_RTT_Init();      
    DBG_log("\r\n>> System Core Initialized (DWT Enabled).\r\n");

    // --- 2. LCD 初始化与自检 ---
    DBG_log(">> Initializing LCD...\r\n");
    
    // LcdDrvInit 内部调用了 Delay_Ms，现在 Delay_Ms 已经能正常工作了
    LcdDrvInit();           
    
    DBG_log(">> LCD Test Done.\r\n");

    // --- 3. 其他硬件驱动初始化 ---
    RTC_Init();
    Pm25_Init();
    Bat_Init();
    SHT20_Init();
    Task_Key_Init();
    
    DBG_log(">> Hardware Drivers Initialized.\r\n");

    // --- 4. 调度器初始化 ---
    Scheduler_Init();
     // [关键] 强制置位 UI 更新标志，确保进入循环后立即绘制主页
    SysData_Set_UINeedUpdate(true);
    
    
    DBG_log(">> Scheduler Initialized. Entering Loop...\r\n");
    
    // --- 5. 开启中断并运行 ---
    __enable_irq();

    while (1)
    {
        Scheduler_Run();
    }
}