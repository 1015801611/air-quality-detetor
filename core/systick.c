/**
 * @file    systick.c
 * @brief   系统心跳与调度器驱动实现
 * @author  Cline (AI Assistant)
 * @date    2025-11-21
 */
#include "systick.h"
#include "gd32f30x.h"
#include "sys_scheduler.h" // 引入调度器头文件

/** @brief 系统自启动以来运行的毫秒数 */
static volatile uint64_t s_sysRunTimeMs = 0;

/**
 * @brief   初始化 SysTick 定时器
 */
void Systick_Init(void)
{
    // 配置 SysTick 每 1ms 触发一次中断
    if (SysTick_Config(rcu_clock_freq_get(CK_AHB) / 1000))
    {
        // 如果配置失败，进入死循环
        while(1);
    }
}

/**
 * @brief   获取系统自启动以来的运行时间 (ms)
 */
uint64_t Systick_GetRunTime_ms(void)
{
    uint64_t runtime;
    
    // 读取64位变量的原子操作保护
    __disable_irq();
    runtime = s_sysRunTimeMs;
    __enable_irq();
    
    return runtime;
}

/**
 * @brief   SysTick 中断服务函数 (入口)
 * @note    此函数在 gd32f30x_it.c (或类似文件) 的 SysTick_Handler 中被调用。
 *          为保持模块化，我们将在这里定义它，您需要确保中断向量指向这里。
 *          或者，更常见的做法是直接在 `gd32f30x_it.c` 的 `SysTick_Handler` 中
 *          调用 Systick_Inc_ms() 和 Sched_Update()。
 *          这里我们先定义标准的中断处理函数名。
 */
void SysTick_Handler(void)
{
    s_sysRunTimeMs++;
    Scheduler_Update(); // 更新调度器
}
