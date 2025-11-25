#ifndef __TASK_KEY_H__
#define __TASK_KEY_H__

#include <stdint.h>

/*==================================================================================================
* PUBLIC FUNCTION PROTOTYPES
==================================================================================================*/

/**
 * @brief  按键任务初始化
 * @note   【必须】在 scheduler 启动前调用一次 (通常在 main.c 中)。
 * 负责配置 GPIO 时钟、引脚模式以及注册回调函数。
 * @param  None
 * @retval None
 */
void Task_Key_Init(void);

/**
 * @brief  按键扫描任务
 * @note   此任务应由调度器周期性调用 (推荐周期 20ms)。
 * 它负责轮询按键状态机，识别单击、双击和长按。
 * @param  arg: 未使用 (必须匹配调度器函数签名)
 * @retval None
 */
void Task_Key_Scan(void *arg);

#endif // __TASK_KEY_H__