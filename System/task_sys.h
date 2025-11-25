#ifndef __TASK_SYS_H__
#define __TASK_SYS_H__

#include <stdint.h>

/*==================================================================================================
*                                      PUBLIC FUNCTION PROTOTYPES
==================================================================================================*/

/**
 * @brief  RTC Time Update Task.
 * @note   This task is scheduled to run periodically (e.g., every 1000ms). It fetches the current
 *         time from the RTC driver and updates the central system data blackboard. It is also the
 *         designated place for refreshing the system watchdog.
 * @param  arg: Unused. Required to match the scheduler's function signature.
 * @retval None
 */
void Task_RTC_Update(void *arg);


/**
 * @brief  Initiates a system software reset.
 * @note   This function can be called for system error recovery or other critical situations
 *         that require a full system restart.
 * @param  None
 * @retval None
 */
void Sys_SoftReset(void);


#endif // __TASK_SYS_H__
