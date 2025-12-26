/**
 * @file    delay.c
 * @brief   基于 DWT (Data Watchpoint and Trace) 的高精度阻塞延时函数
 * @author  Gemini/User
 * @date    2025-11-21
 * @version 1.0
 */
#include "delay.h"
#include "gd32f30x.h" // 根据您的 MCU 型号

static uint32_t s_cpuFreqHz = 0; /**< CPU AHB 总线时钟频率 (Hz) */

/**
 * @brief   初始化高精度延时组件
 * @note    该函数必须在系统时钟配置完成后调用，以获取正确的 CPU 频率。
 *          它会使能 Cortex-M 内核的 DWT 单元，用作高精度时钟源。
 * @param   None
 * @return  None
 */
void Delay_Init(void)
{
    // 获取内核时钟频率
    s_cpuFreqHz = rcu_clock_freq_get(CK_SYS); 

    // 使能 DWT 的 TRCENA 位
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    // 使能 DWT 计数器
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    // 复位计数器
    DWT->CYCCNT = 0;
}

/**
 * @brief   微秒级阻塞延时
 * @note    这是一个阻塞函数，会精准等待指定的微秒数。
 *          由于是忙等待，长时间调用会增加功耗。
 * @param   us 要延时的微秒数
 * @return  None
 */
void Delay_Us(uint32_t us)
{
    uint32_t startTick = DWT->CYCCNT;
    uint32_t waitTicks = us * (s_cpuFreqHz / 1000000);

    while ((DWT->CYCCNT - startTick) < waitTicks);
}

/**
 * @brief   毫秒级阻塞延时
 * @note    这是一个阻塞函数，通过循环调用微秒延时实现。
 *          同样是忙等待，会占用 CPU 资源。
 * @param   ms 要延时的毫秒数
 * @return  None
 */
void Delay_Ms(uint32_t ms)
{
    // 循环调用微秒延时
    for (uint32_t i = 0; i < ms; i++) {
        Delay_Us(1000);
    }
}
