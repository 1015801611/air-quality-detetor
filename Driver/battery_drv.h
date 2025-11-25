/**
 * @file    battery_drv.h
 * @brief   电池驱动模块头文件
 * 定义电池状态枚举、电量等级枚举及对外接口
 * @author  User
 * @date    2025-11-21
 */

#ifndef _BATTERY_DRV_H_
#define _BATTERY_DRV_H_

#include <stdint.h>

/**
 * @brief 电池充电状态枚举
 */
typedef enum
{
    BATTERY_IS_CHARGING,    /**< 正在充电 */
    BATTERY_CHARGE_FULL,    /**< 充电完成 (已充满) */
    BATTERY_NOT_CHARGE,     /**< 未充电 (电池供电模式) */
} BatteryState_t;

/**
 * @brief 电池电量等级枚举 (0-4格)
 */
typedef enum
{
    BATTERY_LEVEL_GRID_0,   /**< 0格 (低电量/空) */
    BATTERY_LEVEL_GRID_1,   /**< 1格 */
    BATTERY_LEVEL_GRID_2,   /**< 2格 */
    BATTERY_LEVEL_GRID_3,   /**< 3格 */
    BATTERY_LEVEL_GRID_4,   /**< 4格 (满电) */
    OTHERLEVEL              /**< 其他/未知状态 */
} BatteryLevel_t;

/**
 * @brief  电池驱动初始化
 * @note   初始化ADC及相关GPIO
 */
void Bat_Init(void);

/**
 * @brief  获取电池电压
 * @return uint16_t 电压值，单位: mV
 */
uint16_t Bat_GetVoltage_mV(void);

/**
 * @brief  获取电池充电状态
 * @return BatteryState_t 充电中/充满/未充电
 */
BatteryState_t Bat_GetState(void);

/**
 * @brief  获取电池电量等级
 * @return BatteryLevel_t 当前电量格数
 */
BatteryLevel_t Bat_GetLevel(void);

/**
 * @brief  电池驱动主处理函数
 * @note   需周期性调用 (建议 200ms - 500ms)
 * 该函数内部包含一阶低通滤波和滞回逻辑更新
 */
void Bat_Poll(void);

/**
 * @brief  电池驱动测试函数
 * @note   打印调试信息
 */
void Bat_Test(void);

#endif /* _BATTERY_DRV_H_ */
