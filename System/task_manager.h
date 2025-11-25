/**
 * @file    task_manager.h
 * @brief   [接口层] 任务管理总表
 * @details 
 * 1. 包含所有具体任务模块的头文件。
 * 2. 作为 sys_scheduler.c 唯一依赖的头文件。
 * @author  User
 * @date    2025-11-21
 */

#ifndef _TASK_MANAGER_H_
#define _TASK_MANAGER_H_

/* ============================================================
 * 引入各分类任务的头文件
 * ============================================================ */

/* 1. 驱动/协议处理层 (Producers) */
// #include "task_key.h"    // 如果你有独立的按键任务头文件
#include "task_wifi.h"      // 新增: WiFi AT处理
#include "task_sensor.h"    // 包含 SHT20_Process, PM25_Process

/* 2. 数据汇聚层 (Aggregators) */
// task_sensor.h 中已包含 Task_Sensor_Update

/* 3. 系统维护层 (Maintainers) */
#include "task_sys.h"       // 新增: Task_Sys_Update

/* 4. 业务与交互层 (Consumers) */
#include "task_ui.h"        // 新增: Task_UI_Update

#endif /* _TASK_MANAGER_H_ */