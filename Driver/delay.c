/*
 * delay.c
 *
 * 描述: DWT 和 SysTick 统一延时库的实现。
 */
 
#include "delay.h"

/*
 * 全局变量定义
 */

/* SysTick 毫秒计数器 (volatile 确保不被优化) */
static volatile uint64_t g_sysRunTime = 0; 

/* DWT 使用的 AHB 时钟频率 (g_sysClock) */
 static uint32_t g_sysClock = 0;            


/**
***********************************************************
* @brief DWT和SysTick统一初始化配置
***********************************************************
*/
void DelayInit(void)
{
    /* * 【关键】获取 AHB (内核) 时钟频率
     * SysTick 和 DWT->CYCCNT 都是由 HCLK (CK_AHB) 驱动的
     */
    g_sysClock = rcu_clock_freq_get(CK_AHB);

    /* 1. 初始化 DWT (用于 DelayNus) */
    
    /* 开启 TRC */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;

    /* 开启计数功能 */
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    /* 计数清零 */
    DWT->CYCCNT = 0;

    /* 2. 初始化 SysTick (用于 DelayNms 和 GetSysRunTime) */
    
    /* 配置 SysTick 1ms 中断一次 */
    SysTick_Config(g_sysClock / 1000); 
    
    /* (可选) 设置SysTick为最低中断优先级 */
    // nvic_irq_priority_set(SysTick_IRQn, 0x0F, 0x0F);
}


/**
 * @brief 获取 AHB (内核) 时钟频率
 * @return g_sysClock 的值
 */
uint32_t GetSysClock(void)
{
    return g_sysClock;
}
/**
***********************************************************
* @brief SysTick 中断服务函数 (1ms 一次)
* @brief 注意: 此函数定义在这里, 请勿在 gd32f30x_it.c 中重复定义
***********************************************************
*/
void SysTick_Handler(void)
{
    g_sysRunTime++;
}

/**
***********************************************************
* @brief 获取系统运行时间 (毫秒, 64位原子读取)
***********************************************************
*/
uint64_t GetSysRunTime(void)
{
    uint64_t runTime;
    
    /* 关闭全局中断, 防止读取64位变量时被中断打断 (数据撕裂) */
    __disable_irq();
    runTime = g_sysRunTime;
    __enable_irq();
    
    return runTime;
}

/**
***********************************************************
* @brief 毫秒级延时 (基于SysTick)
***********************************************************
*/
void DelayNms(uint32_t nMs)
{
    uint64_t tickStart;
    
    tickStart = GetSysRunTime(); // 获取当前毫秒时间
    
    /* 循环等待, 直到 (当前时间 - 开始时间) >= 延时时间 */
    while ((GetSysRunTime() - tickStart) < nMs)
    {
        /* (可以在此喂狗, WDG_Feed()) */
    }
}

/**
***********************************************************
* @brief 微秒级延时 (基于DWT)
***********************************************************
*/
void DelayNus(uint32_t nUs)
{
    uint32_t tickStart = DWT->CYCCNT;
    uint32_t ticksToWait;

    /* * 转换为nUs对应的时钟跳动次数
     * (g_sysClock / 1000000) 是 1us 对应的 DWT 节拍数
     */
    ticksToWait = nUs * (g_sysClock / 1000000);

    /* 延时等待 (DWT->CYCCNT 会自动处理32位回绕) */
    while ((DWT->CYCCNT - tickStart) < ticksToWait);
}