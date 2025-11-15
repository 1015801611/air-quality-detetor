/*
 * sht20.c
 *
 * 描述: SHT20 驱动的非阻塞实现。
 * 
 */
 
#include "sht20.h"
#include "soft_I2C.h" 
#include "delay.h" 

/*
 * =========================================================
 * 宏定义
 * =========================================================
 */

/*
 * CRC8 校验和的多项式 (Polynomial)
 * (根据 SHT20 数据手册: P(x) = x^8 + x^5 + x^4 + 1 -> 0x131)
 */
#define CRC8_POLYNOMIAL 0x131

/*
 * 应用层: 两次完整(温+湿)测量之间的间隔 (ms)
 */
#define APP_MEASUREMENT_INTERVAL_MS 1000 


/*
 * =========================================================
 * 文件级 (Static) 变量
 * =========================================================
 */

/*
 * SHT20 驱动层状态机 (管理 I2C 读写)
 */
static enum {
    SHT20_STATE_IDLE,       // 空闲, 等待触发
    SHT20_STATE_WAITING     // 已发送命令, 正在等待测量完成
} g_sht20_state = SHT20_STATE_IDLE;

static uint64_t g_measurement_start_time = 0; // 开始测量的时间戳
static uint8_t  g_expected_delay_ms = 0;      // 本次测量需要等待的时间


/*
 * SHT20 应用层状态机 (管理"测温->测湿->冷却"的循环)
 * 
 */
static enum {
    APP_STATE_START_TEMP,    // 1. 准备触发温度测量
    APP_STATE_WAIT_TEMP,     // 2. 等待温度测量完成
    APP_STATE_START_HUMID,   // 3. 准备触发湿度测量
    APP_STATE_WAIT_HUMID,    // 4. 等待湿度测量完成
    APP_STATE_COOLDOWN       // 5. 等待 1s 间隔
} g_app_state = APP_STATE_START_TEMP;

static uint64_t g_app_cooldown_start = 0; // 用于 1s 轮询间隔
static uint16_t g_raw_temp = 0;           // 临时存储原始温度
static uint16_t g_raw_humid = 0;          // 临时存储原始湿度


/*
 * =========================================================
 * 私有辅助函数
 * =========================================================
 */

/**
 * @brief 【私有】检查 SHT20 数据的 CRC8 校验和
 * @param data: 指向包含2个字节测量数据 (MSB, LSB) 的数组
 * @param crc_value: 从 SHT20 读取到的第3个字节 (CRC)
 * @return SHT20_OK (0) 或 SHT20_CHECKSUM_ERROR (4)
 */
static uint8_t SHT20_CheckCRC(uint8_t data[], uint8_t crc_value)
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

    if (crc == crc_value)
        return SHT20_OK;
    else
        return SHT20_CHECKSUM_ERROR;
}

/*
 * =========================================================
 * 公共 API 函数
 * =========================================================
 */

/**
 * @brief 初始化 SHT20 驱动 (本质上是初始化I2C GPIO)
 * @note  如果soft_i2c 模块需要初始化, 请在此处调用。
 * @param  无
 * @return 无
 */
void SHT20_Init(void)
{
    soft_i2c_gpio_config(); // 初始化 I2C GPIO
}

/**
 * @brief 对 SHT20 执行软复位 (阻塞函数)
 * @note  此函数会阻塞 SHT20_RESET_TIME_MS (约15ms)。
 * 它会重置【驱动层】和【应用层】两个状态机。
 * @param  无
 * @return SHT20_OK (0) 或 I2C 错误码 (I2C_ACK_ERROR 等)
 */
uint8_t SHT20_SoftReset(void)
{
    uint8_t status;

    if ((status = i2c_start()) != I2C_OK) return status;

    if ((status = i2c_send_byte(SHT20_ADDR_WRITE)) != I2C_OK) 
    {
        i2c_stop();
        return status; 
    }

    if ((status = i2c_send_byte(SHT20_CMD_SOFT_RESET)) != I2C_OK) 
    {
        i2c_stop();
        return status; 
    }
    
    i2c_stop();
    
    // 软复位需要等待启动时间
    DelayNms(SHT20_RESET_TIME_MS); 
    
    // 修复: 必须同时重置两个状态机
    g_sht20_state = SHT20_STATE_IDLE; 
    g_app_state = APP_STATE_START_TEMP; // 确保应用层也复位
    
    return SHT20_OK;
}


/**
 * @brief 【非阻塞】触发一次 SHT20 测量
 * @note  这是一个立即返回的函数。
 * 调用此函数后, SHT20 芯片开始进行A/D转换。
 * @param cmd: 要发送的测量命令 
 * (SHT20_CMD_TEMP_NO_HOLD 或 SHT20_CMD_RH_NO_HOLD)
 * @return 
 * - SHT20_OK (0): 触发成功, 状态机切换到 WAITING
 * - SHT20_ERR_BUSY (0x11): 驱动正忙, 上次测量未完成
 * - SHT20_INVALID_PARAM (0x12): 传入的 cmd 无效
 * - I2C_ACK_ERROR 等: I2C 通信失败
 */
uint8_t SHT20_TriggerMeasurement(uint8_t cmd)
{
    uint8_t status;

    /* 1. 检查驱动是否空闲 */
    if (g_sht20_state != SHT20_STATE_IDLE)
    {
        return SHT20_ERR_BUSY; // 驱动正忙
    }

    /* 2. 发送 "触发测量" 命令 */
    if ((status = i2c_start()) != I2C_OK) return status;

    if ((status = i2c_send_byte(SHT20_ADDR_WRITE)) != I2C_OK) 
    {
        i2c_stop();
        return status; 
    }

    if ((status = i2c_send_byte(cmd)) != I2C_OK) 
    {
        i2c_stop();
        return status; 
    }
    
    i2c_stop(); // 释放总线

    /* 3. 记录状态和启动时间 */
    
    // 记录本次命令需要的等待时间
    if (cmd == SHT20_CMD_TEMP_NO_HOLD) 
    {
        g_expected_delay_ms = SHT20_TEMP_CONVERSION_TIME_MS;
    } 
    else if (cmd == SHT20_CMD_RH_NO_HOLD) 
    {
        g_expected_delay_ms = SHT20_RH_CONVERSION_TIME_MS;
    } else 
    {
        // 未知命令, 不应发生
        return SHT20_INVALID_PARAM; 
    }
    
    // 记录当前时间戳 
    g_measurement_start_time = GetSysRunTime(); 
    
    // 切换状态
    g_sht20_state = SHT20_STATE_WAITING;

    return SHT20_OK;
}


/**
 * @brief 【非阻塞】轮询测量结果
 * @note  此函数必须在 main 循环中被反复调用, 它不会阻塞。
 * 它内部使用 GetSysRunTime() 检查是否达到了测量时间。
 * @param p_raw_data: 存储16位原始数据的指针。
 * (注意: 仅当返回值为 SHT20_MEASUREMENT_DONE 时, 此指针指向的数据才有效)
 * @return 
 * - SHT20_MEASUREMENT_DONE (0): 测量完成, p_raw_data 有效
 * - SHT20_MEASUREMENT_PENDING (0x10): 测量中 (时间未到或驱动空闲)
 * - SHT20_CHECKSUM_ERROR (4): CRC 校验失败
 * - I2C_ACK_ERROR 等: I2C 读取失败 (例如传感器未就绪)
 */
uint8_t SHT20_PollMeasurement(uint16_t *p_raw_data)
{
    uint8_t status;
    uint8_t buf[3]; // buf[0]=MSB, buf[1]=LSB, buf[2]=CRC

    /* 1. 检查状态: 是否处于“等待”中 */
    if (g_sht20_state != SHT20_STATE_WAITING)
    {
        return SHT20_MEASUREMENT_PENDING; 
    }

    /* 2. 检查时间是否到达 */
    uint64_t current_time = GetSysRunTime();
    
    if ( (current_time - g_measurement_start_time) < g_expected_delay_ms )
    {
        // 时间还没到, 马上返回, 不阻塞
        return SHT20_MEASUREMENT_PENDING;
    }
    
    // --- 时间到了, 执行 I2C 读取 ---
    
    /* 3. 读取 3 个字节的数据 (MSB, LSB, CRC) */
    if ((status = i2c_start()) != I2C_OK) 
    {
        g_sht20_state = SHT20_STATE_IDLE; // 出错, 恢复 IDLE
        return status;
    }
    
    if ((status = i2c_send_byte(SHT20_ADDR_READ)) != I2C_OK) {
        i2c_stop();
        g_sht20_state = SHT20_STATE_IDLE; 
        return status; // 传感器可能还没准备好 (ACK 错误)
    }

    /* 读取 MSB, 并发送 ACK */
    if ((status = i2c_read_byte(&buf[0], I2C_SEND_ACK)) != I2C_OK) {
        i2c_stop();
        g_sht20_state = SHT20_STATE_IDLE;
        return status;
    }
    /* 读取 LSB, 并发送 ACK */
    if ((status = i2c_read_byte(&buf[1], I2C_SEND_ACK)) != I2C_OK) {
        i2c_stop();
        g_sht20_state = SHT20_STATE_IDLE;
        return status;
    }
    /* 读取 CRC, 并发送 NACK */
    if ((status = i2c_read_byte(&buf[2], I2C_SEND_NACK)) != I2C_OK) {
        i2c_stop();
        g_sht20_state = SHT20_STATE_IDLE;
        return status;
    }
    
    i2c_stop(); // 完成读取

   /* 4. 校验 CRC8 */
    if (SHT20_CheckCRC(buf, buf[2]) != SHT20_OK) 
    { 
        g_sht20_state = SHT20_STATE_IDLE; // CRC 错误, 恢复 IDLE
        return SHT20_CHECKSUM_ERROR;
    }

    /* 5. 组合数据 (并清除 LSB 的最后两位状态位) */
    *p_raw_data = ((uint16_t)buf[0] << 8) | (buf[1] & 0xFC);

    /* 6. 恢复 IDLE 状态, 准备下次测量 */
    g_sht20_state = SHT20_STATE_IDLE;
    
    return SHT20_MEASUREMENT_DONE; // (SHT20_OK = 0)
}


/**
 * @brief 将原始温度数据 (raw) 转换为浮点型摄氏度
 * @note  公式: T = -46.85 + 175.72 * (S_T / 65536)
 * @param raw_temp: 从 SHT20_PollMeasurement 获取的16位原始温度数据
 * @return 浮点型温度值 (单位: ℃)
 */
float SHT20_ConvertToTemperature(uint16_t raw_temp)
{
    // raw_temp 已经是 & 0xFFFC 之后的值
    return -46.85f + 175.72f * (float)raw_temp / 65536.0f;
}

/**
 * @brief 将原始湿度数据 (raw) 转换为浮点型相对湿度
 * @note  公式: RH = -6 + 125 * (S_RH / 65536)
 * @param raw_rh: 从 SHT20_PollMeasurement 获取的16位原始湿度数据
 * @return 浮点型相对湿度值 (单位: %RH)
 */
float SHT20_ConvertToHumidity(uint16_t raw_rh)
{
    // raw_rh 已经是 & 0xFFFC 之后的值
    return -6.0f + 125.0f * (float)raw_rh / 65536.0f;
}


/*
 * =========================================================
 * 应用层状态机 (供 main.c 调用)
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
uint8_t SHT20_Run_StateMachine(float *p_temperature, float *p_humidity)
{
    uint8_t driver_status;
    uint8_t app_return_status = SHT20_PROCESS_BUSY; // 默认返回 "忙"

    switch (g_app_state)
    {
        /* 1. 触发测温 */
        case APP_STATE_START_TEMP:
            // 调用驱动层 API
            if (SHT20_TriggerMeasurement(SHT20_CMD_TEMP_NO_HOLD) == SHT20_OK) {
                g_app_state = APP_STATE_WAIT_TEMP; // 触发成功, 下一步: 等待
            }
            // else: 触发失败 (I2C错或Driver-Busy), 保持当前状态, 下次循环重试
            break;
        
        /* 2. 等待测温完成 */
        case APP_STATE_WAIT_TEMP:
            // 调用驱动层 API
            driver_status = SHT20_PollMeasurement(&g_raw_temp);
            
            if (driver_status == SHT20_MEASUREMENT_DONE) {
                // 温度读完, 成功, 下一步: 触发测湿
                g_app_state = APP_STATE_START_HUMID;
            } else if (driver_status != SHT20_MEASUREMENT_PENDING) {
                // 发生错误 (CRC/I2C), 重置流程
                g_app_state = APP_STATE_START_TEMP;
            }
            // else (PENDING): 保持, 继续等
            break;

        /* 3. 触发测湿 */
        case APP_STATE_START_HUMID:
            // 调用驱动层 API
            if (SHT20_TriggerMeasurement(SHT20_CMD_RH_NO_HOLD) == SHT20_OK) 
            {
                g_app_state = APP_STATE_WAIT_HUMID; // 触发成功, 下一步: 等待
            }
            // else: 触发失败, 重试
            break;

        /* 4. 等待测湿完成 */
        case APP_STATE_WAIT_HUMID:
            // 调用驱动层 API
            driver_status = SHT20_PollMeasurement(&g_raw_humid);
            
            if (driver_status == SHT20_MEASUREMENT_DONE) {
                // ** 关键: 测量全部完成 **
                
                // 1. 转换数据并更新指针
                *p_temperature = SHT20_ConvertToTemperature(g_raw_temp);
                *p_humidity = SHT20_ConvertToHumidity(g_raw_humid);
                
                // 2. 标记本次返回 "数据就绪"
                app_return_status = SHT20_DATA_READY;
                
                // 3. 进入冷却/延时状态
                g_app_cooldown_start = GetSysRunTime(); // 记录当前时间
                g_app_state = APP_STATE_COOLDOWN;
                
            } 
            else if (driver_status != SHT20_MEASUREMENT_PENDING) 
            {
                // 发生错误, 重置
                g_app_state = APP_STATE_START_TEMP;
            }
            // else (PENDING): 保持, 继续等
            break;

        /* 5. 冷却, 等待 1s 间隔 */
        case APP_STATE_COOLDOWN:
            // 非阻塞等待
            if ((GetSysRunTime() - g_app_cooldown_start) >= APP_MEASUREMENT_INTERVAL_MS)
            {
                // 1秒到了, 回去测温度
                g_app_state = APP_STATE_START_TEMP;
            }
            break;
            
        default:
            // 意外状态, 重置
            g_app_state = APP_STATE_START_TEMP;
            break;
    }
    
    return app_return_status;
}