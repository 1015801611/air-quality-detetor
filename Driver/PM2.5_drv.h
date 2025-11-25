/**
 * @file PM2.5_drv.h
 * @brief PM2.5 传感器驱动头文件 (手动环形缓冲学习版)
 * @details 
 * 包含以下核心特性：
 * 1. 状态枚举反馈 (Replacing bool)
 * 2. 历史记录结构体定义
 * 3. 完整的休眠/唤醒/预热管理接口
 * * @author Your Name
 * @date 2025-11-20
 * @version 3.0
 */

#ifndef _PM25_DRV_H_
#define _PM25_DRV_H_

#include <stdint.h>
#include <stdbool.h>

/* ==========================================================================
 * 核心配置宏
 * ========================================================================== */
 
/** * @brief 历史记录缓冲区的最大容量 
 * @note  配合 1分钟/次 的采样率，60 个点对应最近 1 小时的历史趋势。
 */
#define PM25_HISTORY_LEN    60 

/** * @brief 唤醒后的预热时间 (ms) 
 * @note  激光传感器风扇启动需要时间，此时数据不稳定，需屏蔽约 5-10秒。
 */
#define PM25_WARMUP_TIME_MS 5000 

/* ==========================================================================
 * 数据类型定义
 * ========================================================================== */

/**
 * @brief 驱动运行状态枚举
 */
typedef enum {
    PM25_OK             = 0x00, /**< 操作成功，数据有效且最新 */
    PM25_NO_DATA        = 0x01, /**< 缓冲区为空或暂无新数据 */
    PM25_ERROR_CHECKSUM = 0x02, /**< 数据接收成功但校验和错误 */
    PM25_ERROR_TIMEOUT  = 0x03, /**< 传感器无响应 (掉线/心跳超时) */
    PM25_WARMING_UP     = 0x05, /**< 传感器正在预热，数据不可用 */
    PM25_SLEEPING       = 0x06  /**< 传感器处于休眠状态 */
} pm25_status_t;

/**
 * @brief PM2.5 传感器完整数据结构
 */
typedef struct
{
    uint16_t pm1p0Conc;   /**< PM1.0 浓度 (ug/m3) */
    uint16_t pm2p5Conc;   /**< PM2.5 浓度 (ug/m3) */
    uint16_t pm10Conc;    /**< PM10  浓度 (ug/m3) */
    uint16_t pm0p3Num;    /**< >0.3um 颗粒物个数 */
    uint16_t pm0p5Num;    /**< >0.5um 颗粒物个数 */
    uint16_t pm1p0Num;    /**< >1.0um 颗粒物个数 */
    uint16_t pm2p5Num;    /**< >2.5um 颗粒物个数 */
    uint16_t pm5p0Num;    /**< >5.0um 颗粒物个数 */
    uint16_t pm10Num;     /**< >10um  颗粒物个数 */
} Pm25SensorData_t;

/**
 * @brief 历史记录节点 (精简版)
 * @note  为了节省 RAM，历史记录通常只存核心关注的数值。
 */
typedef struct
{
    uint16_t pm2p5Conc;
    uint16_t pm10Conc;
} Pm25HistoryData_t;

/**
 * @brief 空气质量等级
 */
typedef enum 
{
    EXCELLENT,     /**< 优 (0-35) */
    GOOD,          /**< 良 (36-75) */
    MILD,          /**< 轻度污染 (76-115) */
    MODERATE,      /**< 中度污染 (116-150) */
    SEVERE,        /**< 重度污染 (151-250) */
    TERRIBLE,      /**< 严重污染 (>250) */
    OTHERINDEX
} AirQualityLevel_t;


/* ==========================================================================
 * API 函数声明
 * ========================================================================== */

/**
 * @brief 初始化 PM2.5 驱动 (GPIO/UART/Timer)
 */
void Pm25_Init(void);

/**
 * @brief 驱动主逻辑处理 (需周期性调用)
 * @note  处理数据解析、竞态保护及历史记录存入。建议 100ms-500ms 调用一次。
 */
void Pm25_Poll(void);

/**
 * @brief 获取最新传感器数据
 * @param[out] sensorData 接收数据的结构体指针
 * @return pm25_status_t 返回 PM25_OK 表示成功
 */
pm25_status_t Pm25_GetData(Pm25SensorData_t *sensorData);

/**
 * @brief 获取历史趋势数据 (从手动实现的环形缓冲区导出)
 * @param[out] pBuf 用户数组，用于接收历史数据
 * @param[in] maxLen 用户数组的最大长度
 * @return uint8_t 实际导出的数据条数
 */
uint8_t Pm25_GetHistory(Pm25HistoryData_t *pBuf, uint8_t maxLen);

/**
 * @brief 唤醒传感器 (SET=1)
 */
void Pm25_Wakeup(void);

/**
 * @brief 传感器休眠 (SET=0)
 */
void Pm25_Sleep(void);

/**
 * @brief 计算 AQI 等级
 */
AirQualityLevel_t Pm25_GetAirQualityLevel(uint16_t pm2p5Conc);

/**
 * @brief 测试函数
 */
void Pm25_Test(void);

#endif /* _PM25_DRV_H_ */
