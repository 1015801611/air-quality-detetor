#include <stdint.h>
#include "gd32f30x.h"
#include "systick.h"

/*
 * 改进 1: 添加 volatile 关键字
 * 确保编译器不会优化对 g_sysRunTime 的访问
 */
static volatile uint64_t g_sysRunTime;

/**
***********************************************************
* @brief systick初始化
* @param
* @return 
***********************************************************
*/
void SystickInit(void)
{
    /* 使用 AHB 时钟 (HCLK), 1ms 产生一次定时中断 */
    SysTick_Config(rcu_clock_freq_get(CK_AHB) / 1000); 
    
    /* * (可选) 设置 SysTick 中断为最低优先级, 
     * 确保它不会抢占其他更紧急的中断 (例如I2C)
     * nvic_irq_priority_set(SysTick_IRQn, 0x0F, 0x0F);
     */
}

/**
***********************************************************
* @brief 定时中断服务函数，1ms产生一次中断
* @param
* @return 
***********************************************************
*/
void SysTick_Handler(void)
{
    g_sysRunTime++;
}

/**
***********************************************************
* @brief 获取系统运行时间 (毫秒)
* @brief (增加了原子访问保护)
* @param
* @return 以1ms为单位的系统运行时间
***********************************************************
*/
uint64_t GetSysRunTime(void)
{
    uint64_t runTime;

    /*
     * 改进 2: 原子访问
     * 在读取64位变量时, 必须关闭全局中断,
     * 防止 SysTick_Handler 在两次32位读取之间执行, 导致数据撕裂。
     */
    __disable_irq(); // 关闭全局中断
    
    runTime = g_sysRunTime; // 执行64位读取 (实际是2x32位)
    
    __enable_irq();  // 恢复全局中断
    
    return runTime;
}
