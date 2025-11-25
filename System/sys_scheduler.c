/**
 * @file      sys_scheduler.c
 * @author    Brav
 * @brief     系统任务调度器实现
 * @version   1.1
 * @date      2025-11-21
 * * @copyright Copyright (c) 2023
 */

#include "sys_scheduler.h"
#include <stddef.h> // for NULL

// --- 引入外部任务函数的头文件 ---
#include "task_sys.h"
#include "task_sensor.h" 
#include "task_key.h"
#include  "task_ui.h"

/*==================================================================================================
* 外部任务声明 (如果没有头文件)
==================================================================================================*/
// 如果对应的头文件中没有声明函数，可以在这里使用 extern 补充声明
// extern void Task_Key_Scan(void *arg);
// extern void Task_Sht20_Process(void *arg);



/*==================================================================================================
* 任务列表定义
==================================================================================================*/

/**
 * @brief 系统任务列表
 * @note  
 */
static Task_t s_taskList[] = {
    /* runFlag, timer, Period(ms),  Function,          Context */
    { 0,        0,     10,          Task_Driver_Poll,  NULL }, // 驱动轮询 (10ms)
    { 0,        0,     20,          Task_Key_Scan,     NULL }, // 按键扫描 (20ms)
    { 0,        0,     50,          Task_Sht20_Process,NULL }, // SHT20 状态机 (50ms)
    { 0,        0,     200,         Task_UI_Update,    NULL }, // UI 刷新 (100ms)
    { 0,        0,     500,         Task_Sensor_Update,NULL }, // 数据汇总 (500ms)
    { 0,        0,     1000,        Task_RTC_Update,   NULL }, // RTC 更新 (1s)
    
    // { 0,        0,     1000,        Task_Debug_Report, NULL }, // [移除] 调试报告
};

/** @brief 计算任务数量 */
#define TASK_NUM (sizeof(s_taskList) / sizeof(Task_t))


/*==================================================================================================
* 公共函数实现
==================================================================================================*/

/**
 * @brief  调度器初始化
 */
void Scheduler_Init(void)
{
    // 遍历所有任务，将计时器重置为初始状态
    // 这样可以确保所有任务在启动后的第一个周期正确执行
    for (uint8_t i = 0; i < TASK_NUM; i++)
    {
        s_taskList[i].timer = s_taskList[i].period;
        s_taskList[i].runFlag = 0;
    }
}

/**
 * @brief  调度器心跳更新
 * @note   此函数在中断 (SysTick_Handler) 中执行，也就是 "Write" 操作
 */
void Scheduler_Update(void)
{
    for (uint8_t i = 0; i < TASK_NUM; i++)
    {
        if (s_taskList[i].timer > 0)
        {
            s_taskList[i].timer--;
        }
        
        // 当计时器倒数到 0 时
        if (s_taskList[i].timer == 0)
        {
            s_taskList[i].timer = s_taskList[i].period; // 重装载周期
            s_taskList[i].runFlag = 1;                  // 置位运行标志
        }
    }
}

/**
 * @brief  调度器任务分发
 * @note   此函数在 main loop 中执行，也就是 "Read & Execute" 操作
 */
void Scheduler_Run(void)
{
    for (uint8_t i = 0; i < TASK_NUM; i++)
    {
        // 检查是否有任务就绪
        if (s_taskList[i].runFlag == 1)
        {
            // 1. 先清除标志位 (防止任务执行时间过长导致逻辑混乱)
            // 注意：如果要在中断中修改 runFlag，这里需要原子操作保护，
            // 但在这个简单的协同式调度器中，直接赋值通常是可以接受的。
            s_taskList[i].runFlag = 0;

            // 2. 执行任务
            if (s_taskList[i].pFunc != NULL)
            {
                s_taskList[i].pFunc(s_taskList[i].pContext);
            }
        }
    }
}