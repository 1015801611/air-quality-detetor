/**
 * @file    sys_scheduler.h
 * @brief   时间片轮询调度器头文件
 * @details 定义任务结构体及核心调度接口。
 * @author  User
 * @date    2025-11-21
 */

#ifndef _SYS_SCHEDULER_H_
#define _SYS_SCHEDULER_H_

#include <stdint.h>

/**
 * @brief 任务函数指针类型
 * @param arg 指向传递给任务的上下文参数的指针
 */
typedef void (*TaskFunction_t)(void *arg);

/**
 * @brief 调度器任务控制块 (TCB)
 */
typedef struct
{
    volatile uint8_t  runFlag;   /**< 运行标志 (1=就绪, 0=等待) */
    volatile uint16_t timer;     /**< 当前倒计时 (ms) */
    uint16_t          period;    /**< 重装载周期 (ms) */
    TaskFunction_t    pFunc;     /**< 任务执行函数指针 */
    void*             pContext;  /**< 传递给任务的上下文参数 */
} Task_t;

/**
 * @brief  调度器初始化
 * @note   在 main() 开始时调用
 */
void Scheduler_Init(void);

/**
 * @brief  调度器心跳更新
 * @note   【必须】在 SysTick_Handler (1ms中断) 中调用
 */
void Scheduler_Update(void);

/**
 * @brief  调度器任务分发
 * @note   【必须】在 main() 的 while(1) 循环中调用
 */
void Scheduler_Run(void);

#endif /* _SYS_SCHEDULER_H_ */
