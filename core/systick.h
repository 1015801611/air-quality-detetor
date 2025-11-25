/**
 * @file    systick.h
 * @brief   [Core层] 系统心跳与调度器驱动
 * @author  Cline (AI Assistant)
 * @date    2025-11-21
 * @note    负责提供系统运行时基准时间和驱动任务调度器。
 */

#ifndef _SYSTICK_H_
#define _SYSTICK_H_

#include <stdint.h>

/**
 * @brief   初始化 SysTick 定时器
 * @return  无
 * @note    配置为 1ms 中断一次。
 */
void Systick_Init(void);

/**
 * @brief   获取系统自启动以来的运行时间
 * @return  uint64_t 毫秒数 (ms)
 * @note    此函数是线程安全的。
 */
uint64_t Systick_GetRunTime_ms(void);

#endif /* _SYSTICK_H_ */
