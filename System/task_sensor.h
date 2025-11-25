/**
 * @file    task_sensor.h
 * @brief   Sensor task layer for driver polling, data processing, and unified update.
 * @author  Cline (AI Assistant)
 * @date    2025-11-22
 * @note    This layer decouples high-frequency driver interaction from low-frequency data reporting.
 */

#ifndef _TASK_SENSOR_H_
#define _TASK_SENSOR_H_

/**
 * @brief   [Driver Engine] Polls non-blocking drivers.
 * @param   arg Unused. Required for task function signature compatibility.
 * @note    This task should be called at a high frequency (e.g., 10ms) to keep
 *          the underlying driver state machines running.
 */
void Task_Driver_Poll(void *arg);

/**
 * @brief   [Producer] Processes the SHT20 state machine.
 * @param   arg Unused. Required for task function signature compatibility.
 * @note    When data is ready, it's stored in a private shadow cache.
 *          Recommended execution frequency: 50ms.
 */
void Task_Sht20_Process(void *arg);

/**
 * @brief   [Consumer/Reporter] Gathers data from all sensors and updates the system data module.
 * @param   arg Unused. Required for task function signature compatibility.
 * @note    This is the single point of contact for updating sensor data into `sys_data`.
 *          Recommended execution frequency: 500ms.
 */
void Task_Sensor_Update(void *arg);

#endif /* _TASK_SENSOR_H_ */
