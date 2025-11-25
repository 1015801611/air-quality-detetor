/**
 * @file sht20.h
 * @brief SHT20 温湿度传感器驱动头文件 (非阻塞状态机版)
 * @details 
 * 该驱动实现了基于状态机的非阻塞 SHT20 控制逻辑。
 * 特性：
 * - 使用 I2C "No Hold Master" 模式，避免阻塞 MCU。
 * - 集成 CRC8 数据校验。
 * - 内置错误熔断与自动冷却机制，防止硬件故障导致死循环。
 * - 适配 soft_i2c 驱动的新版枚举状态码。
 * * @author (Your Name/Organization)
 * @date 2025-11-19
 * @version 2.0
 */

#ifndef __SHT20_H__
#define __SHT20_H__

#include <stdint.h>
#include "soft_i2c.h" 

/* ==========================================================================
 * 状态码与宏定义
 * ========================================================================== */

/**
 * @brief SHT20 驱动统一状态码枚举
 * @note 包含通用 I2C 状态、驱动内部状态及应用层逻辑状态
 */
typedef enum {
    /* --- 通用状态 (0x00 - 0x0F) --- */
    SHT20_OK                = 0x00, /**< 操作成功 (等同于 I2C_OK) */
    SHT20_ERROR_I2C         = 0x01, /**< 底层 I2C 通信失败 (NACK/BusErr) */
    SHT20_ERROR_CRC         = 0x04, /**< 数据接收成功但 CRC8 校验失败 */
    SHT20_ERROR_TIMEOUT     = 0x05, /**< 内部逻辑超时 */
    
    /* --- 驱动底层特定状态 (0x10 - 0x1F) --- */
    SHT20_MEAS_PENDING      = 0x10, /**< 测量正在进行中 (转换时间未到) */
    SHT20_DRIVER_BUSY       = 0x11, /**< 驱动忙 (上一次测量尚未完成，无法开启新测量) */
    SHT20_INVALID_PARAM     = 0x12, /**< 传入参数无效 */

    /* --- 应用层状态机返回值 (0x20 - 0x2F) --- */
    SHT20_DATA_READY        = 0x00, /**< 周期完成，数据已更新 (复用 SHT20_OK) */
    SHT20_PROCESS_BUSY      = 0x20, /**< 状态机运行中 (正在测量或处于冷却延时) */
    SHT20_PROCESS_ERROR     = 0x21  /**< 本次测量周期出错 (已自动进入冷却恢复状态) */
} sht20_status_t;

/* SHT20 I2C 地址配置 (7位地址 0x40) */
#define SHT20_I2C_ADDRESS       0x40
/** I2C 写地址 (0x80) */
#define SHT20_ADDR_WRITE        (SHT20_I2C_ADDRESS << 1)       
/** I2C 读地址 (0x81) */
#define SHT20_ADDR_READ         ((SHT20_I2C_ADDRESS << 1) | 1) 

/* SHT20 命令字 (No-Hold Master 模式) */
#define SHT20_CMD_TEMP_NO_HOLD  0xF3 /**< 触发温度测量 (非保持) */
#define SHT20_CMD_RH_NO_HOLD    0xF5 /**< 触发湿度测量 (非保持) */
#define SHT20_CMD_SOFT_RESET    0xFE /**< 软复位命令 */

/* 传感器规格书规定的最大转换时间 (单位: ms) */
#define SHT20_TEMP_TIME_MS      85   /**< 温度最大转换时间 (14bit) */
#define SHT20_RH_TIME_MS        29   /**< 湿度最大转换时间 (12bit) */
#define SHT20_RESET_TIME_MS     15   /**< 软复位所需等待时间 */

/* ==========================================================================
 * API 函数声明
 * ========================================================================== */

/**
 * @brief 初始化 SHT20 驱动
 * @details 初始化底层的 I2C GPIO 引脚。
 */
void SHT20_Init(void);

/**
 * @brief 执行 SHT20 软复位
 * @note 这是一个阻塞函数，会占用 CPU 约 15ms。
 * 复位后会重置驱动层和应用层的所有状态机。
 * @return sht20_status_t 
 * - SHT20_OK: 复位指令发送成功
 * - SHT20_ERROR_I2C: I2C 通信失败
 */
sht20_status_t SHT20_SoftReset(void);

/**
 * @brief 【应用层】运行 SHT20 主状态机
 * @details 
 * 该函数是非阻塞的，建议在主循环或定时器任务中周期性调用（推荐周期 10ms ~ 100ms）。
 * 它自动管理 "触发温度 -> 等待 -> 触发湿度 -> 等待 -> 计算 -> 冷却" 的完整流程。
 * * @param[out] p_temperature 指向存储温度值的浮点数指针 (单位: ℃, 可为 NULL)
 * @param[out] p_humidity    指向存储湿度值的浮点数指针 (单位: %RH, 可为 NULL)
 * * @return sht20_status_t
 * - SHT20_DATA_READY (0): 本次测量周期完成，p_temperature 和 p_humidity 已更新。
 * - SHT20_PROCESS_BUSY: 正在测量或冷却中，数据未更新。
 * - SHT20_PROCESS_ERROR: 本次周期发生硬件或校验错误，已自动进入冷却恢复状态。
 */
sht20_status_t SHT20_Run_StateMachine(float *p_temperature, float *p_humidity);

/* * --- 底层 API (通常供状态机内部调用，也可单独使用) --- 
 */

/**
 * @brief 触发一次测量 (非阻塞)
 * @param cmd 测量命令 (SHT20_CMD_TEMP_NO_HOLD 或 SHT20_CMD_RH_NO_HOLD)
 * @return sht20_status_t 
 * - SHT20_OK: 命令发送成功
 * - SHT20_DRIVER_BUSY: 上一次测量尚未完成
 * - SHT20_ERROR_I2C: I2C 通信失败
 */
sht20_status_t SHT20_TriggerMeasurement(uint8_t cmd);

/**
 * @brief 轮询测量结果 (非阻塞)
 * @details 检查时间是否到达，若到达则读取数据并校验 CRC。
 * @param[out] p_raw_data 指向存储 16位 原始数据的指针 (仅在返回 SHT20_OK 时有效)
 * @return sht20_status_t
 * - SHT20_OK: 读取成功且 CRC 校验通过
 * - SHT20_MEAS_PENDING: 等待中 (时间未到)
 * - SHT20_ERROR_I2C: I2C 通信失败 (或传感器 NACK)
 * - SHT20_ERROR_CRC: 数据读取成功但 CRC 校验失败
 */
sht20_status_t SHT20_PollMeasurement(uint16_t *p_raw_data);

/**
 * @brief 将原始数据转换为温度值
 * @param raw_temp 16位原始温度数据
 * @return float 温度值 (℃)
 */
float SHT20_ConvertToTemperature(uint16_t raw_temp);

/**
 * @brief 将原始数据转换为湿度值
 * @param raw_rh 16位原始湿度数据
 * @return float 湿度值 (%RH)
 */
float SHT20_ConvertToHumidity(uint16_t raw_rh);

#endif /* __SHT20_H__ */