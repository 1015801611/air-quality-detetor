/*
 * sht20.h
 *
 * 描述:
 * SHT20 温湿度传感器驱动 (非阻塞状态机版本)。
 * - 使用 "No-Hold-Master" 模式。
 * - 包含 CRC8 校验和功能, 确保数据可靠性。
 *
 * 依赖:
 * - soft_i2c.h (I2C 错误码)
 * - delay.h (用于 GetSysRunTime)
 */

#ifndef __SHT20_H__
#define __SHT20_H__

#include <stdint.h>
#include "soft_i2c.h" // 包含 I2C 错误码 (I2C_OK, I2C_ACK_ERROR...)

/*
 * SHT20 特定的错误码/状态码
 */
#define SHT20_OK               I2C_OK // 0x00, 成功
#define SHT20_CHECKSUM_ERROR   0x04   // CRC 校验和失败

/* SHT20 I2C 7位地址 */
#define SHT20_I2C_ADDRESS 0x40

/* SHT20 I2C 读/写 地址 (8位格式) */
#define SHT20_ADDR_WRITE (SHT20_I2C_ADDRESS << 1)       // 0x80
#define SHT20_ADDR_READ  ((SHT20_I2C_ADDRESS << 1) | 1) // 0x81

/*
 * SHT20 命令 (No-Hold-Master 模式)
 */
#define SHT20_CMD_TEMP_NO_HOLD 0xF3 // 触发温度测量 (不保持)
#define SHT20_CMD_RH_NO_HOLD   0xF5 // 触发湿度测量 (不保持)
#define SHT20_CMD_SOFT_RESET   0xFE // 软复位

/*
 * SHT20 测量所需的最大转换时间 (单位: ms)
 */
#define SHT20_TEMP_CONVERSION_TIME_MS 85
#define SHT20_RH_CONVERSION_TIME_MS   29
#define SHT20_RESET_TIME_MS           15 // 软复位后的启动时间

/*
 * 非阻塞 API 的新状态码
 * (选择 0x10 以上的值, 避免与 I2C 错误码冲突)
 */
// 测量正在进行中, 数据尚未就绪
#define SHT20_MEASUREMENT_PENDING 0x10 
// 驱动正忙, 无法开始新的测量
#define SHT20_ERR_BUSY            0x11
 // 无效的参数
#define SHT20_INVALID_PARAM       0x12  
// 测量完成, 数据在指针中 (等同于 SHT20_OK)
#define SHT20_MEASUREMENT_DONE    SHT20_OK 


/*
 * =========================================================
 * 应用层状态机返回值
 * =========================================================
 */
// 0x00: 一个完整的温湿度周期测量完成, 指针数据已更新
#define SHT20_DATA_READY          SHT20_OK 
// 0x20: 正在测量中, 数据尚未更新 (选一个和I2C/驱动码不冲突的值)
#define SHT20_PROCESS_BUSY        0x20


/*
 * =========================================================
 * 新增: 应用层状态机 ( main.c 调用)
 * =========================================================
 */

/**
 * @brief 【应用层】SHT20 状态机
 * @note  此函数应在 main 循环中被周期性调用。
 * 它内部管理"触发测温->等待->触发测湿->等待->1s冷却"的完整流程。
 * @param p_temperature: 指向 float 的指针, 用于存储最新的温度值
 * @param p_humidity: 指向 float 的指针, 用于存储最新的湿度值
 * @return 
 * - SHT20_DATA_READY (0): 一个完整的温湿度周期测量完成, 指针数据已更新。
 * - SHT20_PROCESS_BUSY (0x20): 正在测量中, 数据尚未更新。
 */
uint8_t SHT20_Run_StateMachine(float *p_temperature, float *p_humidity);




/*
 * =========================================================
 * 非阻塞 API (推荐)
 * =========================================================
 */

/**
 * @brief 【非阻塞】触发一次 SHT20 测量
 * @param cmd: 要发送的测量命令 (SHT20_CMD_TEMP_NO_HOLD 或 SHT20_CMD_RH_NO_HOLD)
 * @return SHT20_OK (0) 表示触发成功,
 * SHT20_ERR_BUSY (0x11) 表示上一次测量还未完成,
 * 或 I2C 错误码。
 */
uint8_t SHT20_TriggerMeasurement(uint8_t cmd);

/**
 * @brief 【非阻塞】轮询测量结果
 * @note  此函数必须在 main 循环中被反复调用。
 * @param p_raw_data: 指向 uint16_t 的指针, 用于存储读回的原始数据
 * (注意: 只有返回值为 DONE 时, 此数据才有效)
 * @return
 * - SHT20_MEASUREMENT_PENDING (0x10): 测量中... (时间未到或驱动空闲)
 * - SHT20_MEASUREMENT_DONE (0x00): 测量完成, p_raw_data 中数据有效
 * - I2C_ACK_ERROR 等 (0x01...): I2C 读取时出错
 * - SHT20_CHECKSUM_ERROR (0x04): CRC校验失败
 */
uint8_t SHT20_PollMeasurement(uint16_t *p_raw_data);

/*
 * =========================================================
 * 数据转换 API
 * =========================================================
 */

/**
 * @brief 将原始温度数据转换为摄氏度
 * @param raw_temp: 从 PollMeasurement 获取的原始数据
 * @return 浮点型温度值 (℃)
 */
float SHT20_ConvertToTemperature(uint16_t raw_temp);

/**
 * @brief 将原始湿度数据转换为相对湿度
 * @param raw_rh: 从 PollMeasurement 获取的原始数据
 * @return 浮点型相对湿度值 (%RH)
 */
float SHT20_ConvertToHumidity(uint16_t raw_rh);


/*
 * =========================================================
 * 辅助 API
 * =========================================================
 */

/**
 * @brief 初始化 SHT20 驱动 (本质上是初始化I2C GPIO)
 */
void SHT20_Init(void);

/**
 * @brief 对 SHT20 执行软复位 (这是一个阻塞函数)
 * @return I2C_OK (0) 或 I2C 错误码
 */
uint8_t SHT20_SoftReset(void);




#endif /* __SHT20_H__ */