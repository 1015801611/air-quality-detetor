/**
 * @file    delay.h
 * @brief   [Driver层] 基于 DWT 的高精度阻塞延时
 * @author  Cline (AI Assistant)
 * @date    2025-11-21
 * @note    此模块不占用任何定时器或 SysTick 资源。
 */

#ifndef _DELAY_H_
#define _DELAY_H_

#include <stdint.h>

/**
 * @brief   延时模块初始化
 * @return  无
 * @note    必须在 main() 早期调用，否则延时函数无效。
 */
void Delay_Init(void);

/**
 * @brief   微秒级阻塞延时
 * @param   us 要延时的时间 (微秒)
 * @return  无
 */
void Delay_Us(uint32_t us);

/**
 * @brief   毫秒级阻塞延时
 * @param   ms 要延时的时间 (毫秒)
 * @return  无
 * @note    此函数是阻塞的，会暂停 CPU 执行。
 */
void Delay_Ms(uint32_t ms);

#endif /* _DELAY_H_ */
