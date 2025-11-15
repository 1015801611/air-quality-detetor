/*
 * delay.h
 *
 * 描述: 
 * 基于 DWT (Cycle Counter) 和 SysTick 的统一高精度延时库。
 * - DelayNus (us延时) 由 DWT 实现, 精度最高。
 * - DelayNms (ms延时) 和 GetSysRunTime (ms计时) 由 SysTick 实现, 可靠。
 *
 * 依赖:
 * - gd32f30x.h (ARM CoreDebug, DWT, SysTick, RCU 定义)
 *
 * 注意:
 * - 必须在 main() 函数开始时调用 DelayInit() 一次。
 * - SysTick_Handler() 在 delay.c 中实现, 
 * 
 */
 
#ifndef __DELAY_H__
#define __DELAY_H__

#include <stdint.h>
#include "gd32f30x.h" // 包含GD32库

/**
 * @brief 获取 AHB (内核) 时钟频率
 * @return g_sysClock 的值
 */
uint32_t GetSysClock(void);

/**
 * @brief 初始化 DWT 和 SysTick 定时器
 * @brief (DWT 用于 us 延时, SysTick 用于 ms 时基)
 */
void DelayInit(void);

/**
 * @brief 微秒(us)级延时 (阻塞型)
 * @brief (基于 DWT->CYCCNT 实现, 使用 CK_AHB)
 * @param nUs: 要延时的微秒数
 */
void DelayNus(uint32_t nUs);

/**
 * @brief 毫秒(ms)级延时 (阻塞型)
 * @brief (基于 SysTick 和 GetSysRunTime() 实现)
 * @param nMs: 要延时的毫秒数
 */
void DelayNms(uint32_t nMs);

/**
 * @brief 获取系统从启动开始运行的毫秒数
 * @brief (带中断保护的64位原子读取)
 * @return 64位的毫秒计数值
 */
uint64_t GetSysRunTime(void);

#endif /* __DELAY_H__ */