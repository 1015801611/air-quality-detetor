/**
 * @file    task_ui.h
 * @brief   [App层] UI 任务接口
 */

#ifndef _TASK_UI_H_
#define _TASK_UI_H_

/**
 * @brief   UI 任务主函数
 * @note    需由调度器周期性调用 (建议 100ms)
 */
void Task_UI_Update(void *arg);

#endif /* _TASK_UI_H_ */