/**
 *******************************************************************************
 * @file    rtc_drv.c
 * @brief   RTC驱动实现 (基于 GD32F30x + IRC40K + time.h库)
 * @date    2025-11-18
 *******************************************************************************
 */
#include "rtc_drv.h"
#include "gd32f30x.h"
#include "gd32f30x_rcu.h"
#include <time.h>  // 必需，提供 time_t, struct tm, mktime, localtime

/* 备份寄存器使用的魔数，用于检测是否第一次上电 */
#define MAGIC_CODE              0x5A5A

/* 内部低速时钟 IRC40K 的典型频率 */
/* 用于分频产生 1Hz 心跳 */
#define RTC_CLOCK_SOURCE_FREQ   40000 

/**
 ***********************************************************
 * @brief RTC硬件初始化 (适配内部IRC40K)
 ***********************************************************
 */
void RTC_Init(void)
{
    /* 1. 使能 PMU 和 BKP 时钟，以便访问备份域 */
    rcu_periph_clock_enable(RCU_PMU);
    rcu_periph_clock_enable(RCU_BKPI);
    
    /* 2. 使能对后备寄存器和 RTC 的写权限 */
    pmu_backup_write_enable();

    /* 检查备份数据区，判断是否需要初始化 */
    if (bkp_read_data(BKP_DATA_0) != MAGIC_CODE)
    {
        /* --- 初始化 RTC 时钟源 --- */
        
        /* 3. 复位备份域 (清除可能存在的旧配置) */
        bkp_deinit();

        /* 4. 【关键】开启内部低速振荡器 (IRC40K) */
        /* 你的系统主频用的是 IRC8M，但 RTC 必须用 IRC40K */
        rcu_osci_on(RCU_IRC40K);
        
        /* 5. 等待 IRC40K 稳定 */
        rcu_osci_stab_wait(RCU_IRC40K);

        /* 6. 【关键】选择 IRC40K 作为 RTC 时钟源 */
        rcu_rtc_clock_config(RCU_RTCSRC_IRC40K);

        /* 7. 使能 RTC 外设时钟 */
        rcu_periph_clock_enable(RCU_RTC);

        /* 8. 等待 RTC 寄存器同步 (必须步骤) */
        rtc_register_sync_wait();

        /* 9. 等待 RTC 写操作完成 */
        rtc_lwoff_wait();

        /* --- 配置 RTC 参数 --- */

        /* 10. 【关键】设置分频系数 */
        /* 目标是产生 1Hz (1秒) 的计数脉冲 */
        /* IRC40K 约为 40000Hz，所以分频值设为 39999 */
        rtc_prescaler_set(RTC_CLOCK_SOURCE_FREQ - 1);

        /* 11. 等待写操作完成 */
        rtc_lwoff_wait();

        /* 12. 初始化计数值为 0 (1970-01-01 00:00:00) */
        rtc_counter_set(0);
        
        /* 13. 等待写操作完成 */
        rtc_lwoff_wait();

        /* 14. 写入魔数，标记初始化已完成 */
        bkp_write_data(BKP_DATA_0, MAGIC_CODE);
    }
    else
    {
        /* 如果已经初始化过 (热启动)，等待同步即可 */
        rtc_register_sync_wait();
        rtc_lwoff_wait();
    }
    
    /* 清除可能存在的复位标志 */
    rcu_all_reset_flag_clear(); // 正确：使用无参的清除全部标志函数
}

/**
 ***********************************************************
 * @brief 设置时间
 * @param time,输入，日历时间
 ***********************************************************
 */
void RTC_SetTime(RtcTime_t *time)
{
    time_t timeStamp;
    struct tm tmInfo;

    /* 填充 struct tm 结构体 (注意年份和月份的偏移) */
    /* tm_year: 年份 - 1900 */
    tmInfo.tm_year = time->year - 1900;
    /* tm_mon:  月份 (0-11) */
    tmInfo.tm_mon  = time->month - 1;
    tmInfo.tm_mday = time->day;
    tmInfo.tm_hour = time->hour;
    tmInfo.tm_min  = time->minute;
    tmInfo.tm_sec  = time->second;
    
    /* 使用标准库函数将日历转换为时间戳 */
    timeStamp = mktime(&tmInfo);
    
    /* 【重要修复】写入RTC寄存器前，必须确保备份域写使能 */
    /* 虽然Init里使能过，但为了安全和防止被其他代码关闭，这里再次使能 */
    pmu_backup_write_enable();

    /* 等待上一次写操作完成 */
    rtc_lwoff_wait();
    
    /* 写入新的计数值 */
    rtc_counter_set((uint32_t)timeStamp);
    
    /* 【建议】再次等待写操作完成 */
    rtc_lwoff_wait();
}

/**
 ***********************************************************
 * @brief 获取时间
 * @param time,输出，日历时间
 ***********************************************************
 */
void RTC_GetTime(RtcTime_t *time)
{
    time_t timeStamp;
    struct tm *tmInfo;
    
    /* 获取当前 RTC 计数器值 (秒数) */
    timeStamp = rtc_counter_get();
    
    /* 使用标准库函数将时间戳转换为日历 */
    /* localtime 返回的是静态缓冲区的指针，在多线程环境下需注意，裸机无所谓 */
    tmInfo = localtime(&timeStamp);
    
    /* 转换回 RtcTime_t 格式 */
    time->year   = tmInfo->tm_year + 1900;
    time->month  = tmInfo->tm_mon + 1;
    time->day    = tmInfo->tm_mday;
    time->hour   = tmInfo->tm_hour;
    time->minute = tmInfo->tm_min;
    time->second = tmInfo->tm_sec;  
}
