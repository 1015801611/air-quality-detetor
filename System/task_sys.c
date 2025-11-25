/**
 * @file      task_sys.c
 * @author    Brav(Brav@brav.org)
 * @brief     System-level tasks, including RTC synchronization and reset logic.
 * @version   1.0
 * @date      2023-11-22
 * 
 * @copyright Copyright (c) 2023
 * 
 */
#include "gd32f30x.h"
#include "task_sys.h"
#include "sys_scheduler.h"
#include "sys_data.h"
#include "rtc_drv.h"
#include "systick.h" // For Sys_SoftReset, if needed for delays.


// Placeholder for watchdog functionality. Include the correct header if available.

/*==================================================================================================
*                                      PUBLIC FUNCTION IMPLEMENTATIONS
==================================================================================================*/

/**
 * @brief  RTC Time Update Task.
 * @note   Scheduled by `sys_scheduler`, this function runs at 1Hz.
 */
void Task_RTC_Update(void *arg)
{
    // The 'arg' parameter is unused in this implementation but is required by the task scheduler's function signature.
    (void)arg;

    // 1. Fetch current time from the RTC hardware driver.
    RtcTime_t now;
    RTC_GetTime(&now);

    // 2. Update the system data blackboard with the new time.
    //    This will also trigger the UI update flag if the time has changed.
    SysData_Set_Time(now);

    // 3. Refresh the Independent Watchdog (IWDG).
    //    Uncomment the following line when watchdog is enabled.
    // IWDG_Reload();
}

#if  0
/**
 * @brief  Initiates a system software reset.
 * @note   This is a blocking call that will not return.
 */
void Sys_SoftReset(void)
{
    // A standard method for a software reset on ARM Cortex-M processors.
    // SCB->AIRCR is Application Interrupt and Reset Control Register.
    // 0x5FA is the VECTKEY write key.
    // 0x04 is the SYSRESETREQ bit.
    __NVIC_SystemReset();
}
#endif