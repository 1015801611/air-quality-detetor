/**
 * @file sht20.c
 * @brief SHT20 驱动实现文件
 * @details 包含底层 I2C 通信逻辑、CRC 校验及应用层状态机实现。
 * @author (Your Name/Organization)
 * @date 2025-11-19
 */

#include "sht20.h"
#include "soft_I2C.h" 
#include "systick.h" 
#include "delay.h"

/* ==========================================================================
 * 宏定义与私有类型
 * ========================================================================== */

/** CRC8 多项式 P(x) = x^8 + x^5 + x^4 + 1 */
#define CRC8_POLYNOMIAL 0x131

/** 应用层配置：两次完整测量周期之间的冷却间隔 (ms) */
#define APP_MEASUREMENT_INTERVAL_MS 1000 

/**
 * @brief 驱动层内部状态枚举
 */
typedef enum {
    SHT20_STATE_IDLE = 0,   /**< 空闲状态，可接受新命令 */
    SHT20_STATE_WAITING     /**< 等待状态，正在进行 A/D 转换 */
} sht20_driver_state_t;

/**
 * @brief 应用层流程状态枚举
 */
typedef enum {
    APP_STATE_START_TEMP = 0, /**< 步骤1: 准备触发温度测量 */
    APP_STATE_WAIT_TEMP,      /**< 步骤2: 等待温度测量完成 */
    APP_STATE_START_HUMID,    /**< 步骤3: 准备触发湿度测量 */
    APP_STATE_WAIT_HUMID,     /**< 步骤4: 等待湿度测量完成 */
    APP_STATE_COOLDOWN        /**< 步骤5: 周期结束，进入冷却或错误恢复 */
} sht20_app_state_t;


/* ==========================================================================
 * 私有变量 (Static)
 * ========================================================================== */

/* 驱动层变量 */
static sht20_driver_state_t g_drv_state = SHT20_STATE_IDLE; /**< 驱动当前状态 */
static uint64_t g_drv_start_time = 0; /**< 测量开始的时间戳 */
static uint8_t  g_drv_wait_ms = 0;    /**< 当前命令需要的等待时间 */

/* 应用层变量 */
static sht20_app_state_t g_app_state = APP_STATE_START_TEMP; /**< 状态机当前步骤 */
static uint64_t g_app_timer = 0;      /**< 应用层通用计时器 (用于冷却) */
static uint16_t g_raw_temp = 0;       /**< 临时存储原始温度数据 */
static uint16_t g_raw_humid = 0;      /**< 临时存储原始湿度数据 */


/* ==========================================================================
 * 私有辅助函数实现
 * ========================================================================== */

/**
 * @brief 计算并校验 CRC8
 * @param[in] data 指向包含数据的数组 (MSB, LSB)
 * @param[in] crc_value 从传感器读取到的校验和字节
 * @return sht20_status_t SHT20_OK 或 SHT20_ERROR_CRC
 */
static sht20_status_t SHT20_CheckCRC(uint8_t data[], uint8_t crc_value)
{
    uint8_t crc = 0;
    uint8_t i, j;

    for (i = 0; i < 2; ++i) 
    {
        crc ^= data[i];
        for (j = 8; j > 0; --j) 
        {
            if (crc & 0x80)
                crc = (crc << 1) ^ CRC8_POLYNOMIAL;
            else
                crc = (crc << 1);
        }
    }
    
    return (crc == crc_value) ? SHT20_OK : SHT20_ERROR_CRC;
}

/* ==========================================================================
 * 公共 API 函数实现
 * ========================================================================== */

/**
 * @brief 初始化 SHT20 驱动
 */
void SHT20_Init(void)
{
    soft_i2c_gpio_config(); 
}

/**
 * @brief 执行 SHT20 软复位 (阻塞)
 */
sht20_status_t SHT20_SoftReset(void)
{
    /* 1. 发送复位命令 (注意: 此处 I2C 操作为阻塞式) */
    if (i2c_start() != I2C_OK) return SHT20_ERROR_I2C;
    
    if (i2c_send_byte(SHT20_ADDR_WRITE) != I2C_OK) { 
        i2c_stop(); 
        return SHT20_ERROR_I2C; 
    }
    
    if (i2c_send_byte(SHT20_CMD_SOFT_RESET) != I2C_OK) { 
        i2c_stop(); 
        return SHT20_ERROR_I2C; 
    }
    
    i2c_stop();
    
    /* 2. 等待传感器重启 */
  Delay_Ms(SHT20_RESET_TIME_MS); 
    
    /* 3. 强制重置所有内部状态机，确保逻辑同步 */
    g_drv_state = SHT20_STATE_IDLE;
    g_app_state = APP_STATE_START_TEMP;
    
    return SHT20_OK;
}

/**
 * @brief 触发一次测量
 */
sht20_status_t SHT20_TriggerMeasurement(uint8_t cmd)
{
    /* 1. 检查驱动是否忙碌 */
    if (g_drv_state != SHT20_STATE_IDLE) return SHT20_DRIVER_BUSY;

    /* 2. 发送 I2C 测量命令 */
    if (i2c_start() != I2C_OK) return SHT20_ERROR_I2C;

    if (i2c_send_byte(SHT20_ADDR_WRITE) != I2C_OK) 
    {
        i2c_stop();
        return SHT20_ERROR_I2C; 
    }

    if (i2c_send_byte(cmd) != I2C_OK) 
    {
        i2c_stop();
        return SHT20_ERROR_I2C; 
    }
    
    i2c_stop(); 

    /* 3. 记录状态，开启非阻塞等待 */
    if (cmd == SHT20_CMD_TEMP_NO_HOLD)      g_drv_wait_ms = SHT20_TEMP_TIME_MS;
    else if (cmd == SHT20_CMD_RH_NO_HOLD)   g_drv_wait_ms = SHT20_RH_TIME_MS;
    else return SHT20_INVALID_PARAM;

    g_drv_start_time = Systick_GetRunTime_ms(); 
    g_drv_state = SHT20_STATE_WAITING;

    return SHT20_OK;
}

/**
 * @brief 轮询测量结果
 */
sht20_status_t SHT20_PollMeasurement(uint16_t *p_raw_data)
{
    uint8_t buf[3]; // 存储 [MSB, LSB, CRC]
    
    /* 1. 检查状态机 */
    if (g_drv_state != SHT20_STATE_WAITING) return SHT20_MEAS_PENDING;

    /* 2. 检查转换时间是否到达 */
    if ((Systick_GetRunTime_ms() - g_drv_start_time) < g_drv_wait_ms)
    {
        return SHT20_MEAS_PENDING;
    }
    
    /* --- 时间到达，开始 I2C 读取 --- */
    
    if (i2c_start() != I2C_OK) 
    {
        g_drv_state = SHT20_STATE_IDLE; 
        return SHT20_ERROR_I2C;
    }
    
    /* 发送读地址 */
    if (i2c_send_byte(SHT20_ADDR_READ) != I2C_OK) 
    {
        i2c_stop();
        g_drv_state = SHT20_STATE_IDLE;
        return SHT20_ERROR_I2C; /* 可能传感器 NACK (未转换完成或不存在) */
    }

    /* 连续读取 3 个字节 */
    if (i2c_read_byte(&buf[0], I2C_SEND_ACK) != I2C_OK) { i2c_stop(); g_drv_state = SHT20_STATE_IDLE; return SHT20_ERROR_I2C; }
    if (i2c_read_byte(&buf[1], I2C_SEND_ACK) != I2C_OK) { i2c_stop(); g_drv_state = SHT20_STATE_IDLE; return SHT20_ERROR_I2C; }
    if (i2c_read_byte(&buf[2], I2C_SEND_NACK) != I2C_OK){ i2c_stop(); g_drv_state = SHT20_STATE_IDLE; return SHT20_ERROR_I2C; }
    
    i2c_stop();

    /* 3. 执行 CRC 校验 */
    if (SHT20_CheckCRC(buf, buf[2]) != SHT20_OK) 
    { 
        g_drv_state = SHT20_STATE_IDLE;
        return SHT20_ERROR_CRC;
    }

    /* 4. 组合数据 (并清除低位状态位) */
    if (p_raw_data)
    {
        *p_raw_data = ((uint16_t)buf[0] << 8) | (buf[1] & 0xFC);
    }

    g_drv_state = SHT20_STATE_IDLE;
    return SHT20_OK;
}

/**
 * @brief 温度单位转换 (Raw -> ℃)
 */
float SHT20_ConvertToTemperature(uint16_t raw_temp)
{
    /* 公式: T = -46.85 + 175.72 * (S_T / 2^16) */
    return -46.85f + 175.72f * (float)raw_temp / 65536.0f;
}

/**
 * @brief 湿度单位转换 (Raw -> %RH)
 */
float SHT20_ConvertToHumidity(uint16_t raw_rh)
{
    /* 公式: RH = -6 + 125 * (S_RH / 2^16) */
    return -6.0f + 125.0f * (float)raw_rh / 65536.0f;
}

/* ==========================================================================
 * 应用层状态机实现
 * ========================================================================== */

/**
 * @brief 运行 SHT20 主状态机 (周期性调用)
 */
sht20_status_t SHT20_Run_StateMachine(float *p_temperature, float *p_humidity)
{
    sht20_status_t driver_status;
    sht20_status_t app_ret = SHT20_PROCESS_BUSY; 

    switch (g_app_state)
    {
        /* --- 阶段 1: 触发温度测量 --- */
        case APP_STATE_START_TEMP:
            driver_status = SHT20_TriggerMeasurement(SHT20_CMD_TEMP_NO_HOLD);
            
            if (driver_status == SHT20_OK) 
            {
                g_app_state = APP_STATE_WAIT_TEMP;
            }
            else if (driver_status != SHT20_DRIVER_BUSY)
            {
                /* 发生 I2C 错误 -> 熔断 -> 进入冷却 */
                app_ret = SHT20_PROCESS_ERROR;
                g_app_timer = Systick_GetRunTime_ms();
                g_app_state = APP_STATE_COOLDOWN;
            }
            break;
        
        /* --- 阶段 2: 等待温度数据 --- */
        case APP_STATE_WAIT_TEMP:
            driver_status = SHT20_PollMeasurement(&g_raw_temp);
            
            if (driver_status == SHT20_OK) 
            {
                /* 温度读取成功 */
                /* 优化: 不使用 break, 直接 Fall-through 到下一状态, 在同一次调度中触发湿度测量 */
                g_app_state = APP_STATE_START_HUMID;
                // fall-through 
            } 
            else if (driver_status == SHT20_MEAS_PENDING) 
            {
                break; /* 继续等待 */
            }
            else 
            {
                /* 发生 CRC 或 I2C 错误 -> 熔断 */
                app_ret = SHT20_PROCESS_ERROR;
                g_app_timer = Systick_GetRunTime_ms();
                g_app_state = APP_STATE_COOLDOWN;
                break;
            }
            /* 这里的 Fall-through 是为了紧接着执行 START_HUMID */

        /* --- 阶段 3: 触发湿度测量 --- */
        case APP_STATE_START_HUMID:
            driver_status = SHT20_TriggerMeasurement(SHT20_CMD_RH_NO_HOLD);
            
            if (driver_status == SHT20_OK) 
            {
                g_app_state = APP_STATE_WAIT_HUMID;
            }
            else if (driver_status != SHT20_DRIVER_BUSY)
            {
                /* 错误 -> 熔断 */
                app_ret = SHT20_PROCESS_ERROR;
                g_app_timer = Systick_GetRunTime_ms();
                g_app_state = APP_STATE_COOLDOWN;
            }
            break;

        /* --- 阶段 4: 等待湿度数据 --- */
        case APP_STATE_WAIT_HUMID:
            driver_status = SHT20_PollMeasurement(&g_raw_humid);
            
            if (driver_status == SHT20_OK) 
            {
                /* 测量全部完成，进行数据转换并输出 */
                if (p_temperature) *p_temperature = SHT20_ConvertToTemperature(g_raw_temp);
                if (p_humidity)    *p_humidity    = SHT20_ConvertToHumidity(g_raw_humid);
                
                app_ret = SHT20_DATA_READY;
                
                /* 任务完成，进入冷却状态 */
                g_app_timer = Systick_GetRunTime_ms();
                g_app_state = APP_STATE_COOLDOWN;
            } 
            else if (driver_status == SHT20_MEAS_PENDING) 
            {
                break; 
            }
            else 
            {
                /* 错误 -> 熔断 */
                app_ret = SHT20_PROCESS_ERROR;
                g_app_timer = Systick_GetRunTime_ms();
                g_app_state = APP_STATE_COOLDOWN;
            }
            break;

        /* --- 阶段 5: 冷却 / 错误恢复延时 --- */
        case APP_STATE_COOLDOWN:
            if ((Systick_GetRunTime_ms() - g_app_timer) >= APP_MEASUREMENT_INTERVAL_MS)
            {
                /* 冷却时间结束，重新开始下一轮测量 */
                g_app_state = APP_STATE_START_TEMP;
            }
            break;
            
        default:
            /* 异常状态自动复位 */
            g_app_state = APP_STATE_START_TEMP;
            break;
    }
    
    return app_ret;
}