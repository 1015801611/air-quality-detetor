/**
 * @file PM2.5_drv.c
 * @brief PM2.5 传感器 (GD32F30x平台) 驱动程序
 * * - 实现了PM2.5传感器的UART数据接收、解析和电源控制。
 * - 采用UART中断接收，数据在 Pm25DrvProc() 中解析。
 * - 依赖于 GD32F30x 固件库和 systick 模块。
 * * @note 
 * - 协议格式: 0x42 0x4D (帧头) + 2B (长度) + N(数据) + 2B (校验和)
 * - 数据总长度为 32 字节。
 * - 主循环中必须周期性调用 Pm25DrvProc()。
 * - [!] 此版本保留了 ISR 和主循环间的竞态条件，供学习和修改。
 * * @author 您的名字 (you@email.com)
 * @version 1.0 
 * @date 2025-11-17
 */

#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include "gd32f30x.h"
#include "PM2.5_drv.h"
#include "delay.h"  // 用于 GetSysRunTime()
#include "RTT_Debug.h"  

// =========================================================
// 1. 宏定义 (Defines)
// =========================================================

/**
***********************************************************************
包格式：帧头0  帧头1  数据长度高8位  数据长度低8位                 功能字           和校验高8位   和校验低8位
        0x42   0x4d	        0x00	      0x1C	     ...		...		...		...		SumH	      SumL	    总计32字节
*********************************************************************** */
#define FRAME_HEAD_0        0x42  
#define FRAME_HEAD_1        0x4D
#define PACKET_DATA_LEN     32  // 包长度

#define REPLY_TIMEOUT       3000   // 传感器响应超时 (ms)

// --- 硬件抽象宏 ---
#define PM25_USART_PERIPH      USART0
#define PM25_USART_RCU         RCU_USART0
#define PM25_USART_IRQn        USART0_IRQn
#define PM25_USART_IRQHandler  USART0_IRQHandler

#define PM25_TX_GPIO_PORT      GPIOA
#define PM25_TX_GPIO_PIN       GPIO_PIN_9
#define PM25_TX_GPIO_RCU       RCU_GPIOA

#define PM25_RX_GPIO_PORT      GPIOA
#define PM25_RX_GPIO_PIN       GPIO_PIN_10
#define PM25_RX_GPIO_RCU       RCU_GPIOA

#define PM25_PWR_GPIO_PORT     GPIOA
#define PM25_PWR_GPIO_PIN      GPIO_PIN_6
#define PM25_PWR_GPIO_RCU      RCU_GPIOA

// --- 数据包偏移量 ---
#define PKT_OFFSET_PM1P0_CONC_H  4   // PM1.0 浓度 (标准颗粒物)
#define PKT_OFFSET_PM1P0_CONC_L  5
#define PKT_OFFSET_PM2P5_CONC_H  6   // PM2.5 浓度 (标准颗粒物)
#define PKT_OFFSET_PM2P5_CONC_L  7
#define PKT_OFFSET_PM10_CONC_H   8   // PM10 浓度 (标准颗粒物)
#define PKT_OFFSET_PM10_CONC_L   9
// (PM1.0/2.5/10 大气环境下 偏移量为 10-15)
#define PKT_OFFSET_PM0P3_NUM_H   16  // 0.1升空气中 >0.3um 颗粒物个数
#define PKT_OFFSET_PM0P3_NUM_L   17
#define PKT_OFFSET_PM0P5_NUM_H   18  // 0.1升空气中 >0.5um 颗粒物个数
#define PKT_OFFSET_PM0P5_NUM_L   19
#define PKT_OFFSET_PM1P0_NUM_H   20  // 0.1升空气中 >1.0um 颗粒物个数
#define PKT_OFFSET_PM1P0_NUM_L   21
#define PKT_OFFSET_PM2P5_NUM_H   22  // 0.1升空气中 >2.5um 颗粒物个数
#define PKT_OFFSET_PM2P5_NUM_L   23
#define PKT_OFFSET_PM5P0_NUM_H   24  // 0.1升空气中 >5.0um 颗粒物个数
#define PKT_OFFSET_PM5P0_NUM_L   25
#define PKT_OFFSET_PM10_NUM_H    26  // 0.1升空气中 >10um 颗粒物个数
#define PKT_OFFSET_PM10_NUM_L    27

#define PKT_OFFSET_CHECKSUM_H    30  // 校验和高位
#define PKT_OFFSET_CHECKSUM_L    31  // 校验和低位
#define PKT_CHECKSUM_CALC_LEN    30  // 参与校验和计算的数据长度 (字节 0 到 29)


// =========================================================
// 2. 静态变量 (Static Variables)
// =========================================================

// [!] 警告: 此缓冲区在 ISR 和主循环中共享，存在竞态条件
static uint8_t g_rcvDataBuf[PACKET_DATA_LEN];
// [!] 警告: 此标志在 ISR 和主循环中共享，存在竞态条件
static bool g_pktRcvd = false;

static bool g_pm25IsOk = false;           // 标志：传感器数据是否有效
static Pm25SensorData_t g_sensorData;     // 存储解析后的传感器数据


// =========================================================
// 3. 静态 (Private) 函数实现
// =========================================================

/**
 * @brief 初始化 PM2.5 传感器的 UART GPIO
 */
static void Pm25UartGpioInit(void)
{
	rcu_periph_clock_enable(PM25_TX_GPIO_RCU);
    // 假设 TX 和 RX 在同一个 GPIOA 上, RCU 只需要使能一次
	// rcu_periph_clock_enable(PM25_RX_GPIO_RCU); 
	
    // PA9 (USART0_TX)
	gpio_init(PM25_TX_GPIO_PORT, GPIO_MODE_AF_PP, GPIO_OSPEED_10MHZ, PM25_TX_GPIO_PIN);
    // PA10 (USART0_RX)
	gpio_init(PM25_RX_GPIO_PORT, GPIO_MODE_IPU, GPIO_OSPEED_10MHZ, PM25_RX_GPIO_PIN);
}

/**
 * @brief 初始化 PM2.5 传感器的 UART 外设
 * @param baudRate 波特率 (例如 9600)
 */
static void Pm25UartPeriphInit(uint32_t baudRate)
{
	/* 使能UART时钟 */
	rcu_periph_clock_enable(PM25_USART_RCU);
	/* 复位UART */
	usart_deinit (PM25_USART_PERIPH);
	/* 设置波特率 */ 
	usart_baudrate_set(PM25_USART_PERIPH, baudRate);
	/* 使能发送功能 */
	usart_transmit_config(PM25_USART_PERIPH, USART_TRANSMIT_ENABLE);
	/* 使能接收功能 */
	usart_receive_config(PM25_USART_PERIPH, USART_RECEIVE_ENABLE);
	/* 使能串口接收中断 (RBNE: 读缓冲区非空) */
	usart_interrupt_enable(PM25_USART_PERIPH, USART_INT_RBNE);
	/* 使能串口中断 (NVIC) */
	nvic_irq_enable(PM25_USART_IRQn, 0, 0);
	/* 使能UART */ 
	usart_enable(PM25_USART_PERIPH);
}

/**
 * @brief 初始化 PM2.5 传感器的电源控制引脚 (GPIOA PIN6)
 */
static void Pm25PowerInit(void)
{
	rcu_periph_clock_enable(PM25_PWR_GPIO_RCU);                             
	gpio_init(PM25_PWR_GPIO_PORT, GPIO_MODE_OUT_PP, GPIO_OSPEED_50MHZ, PM25_PWR_GPIO_PIN);  //推挽输出                        
}

// 电源控制宏
#define PM25_POWER_ENABLE()       gpio_bit_set(PM25_PWR_GPIO_PORT, PM25_PWR_GPIO_PIN)    // 输出高电平
#define PM25_POWER_DISABLE()      gpio_bit_reset(PM25_PWR_GPIO_PORT, PM25_PWR_GPIO_PIN)  // 输出低电平


/**
 * @brief 从大端序(Big-Endian)缓冲区中提取一个 uint16_t
 * @param buf 指向包含高字节的缓冲区指针
 * @return uint16_t 组合后的值
 */
static inline uint16_t BE_BufToU16(const uint8_t* buf)
{
    return (uint16_t)(buf[0] << 8 | buf[1]);
}

/**
 * @brief 计算数据校验和
 * @param data 存储数组的首地址
 * @param len 要计算的元素的个数
 * @return uint16_t 累加和
 */
static uint16_t CalSum(const uint8_t *data, uint32_t len)
{
	uint16_t sum = 0;
	for (uint16_t i = 0; i < len; i++)
	{
		sum += data[i];
	}
	return sum;
}

/**
 * @brief PM2.5 串口接收状态机状态
 */
typedef enum {
    RX_STATE_WAIT_HEAD_0,  // 状态 0: 等待 0x42
    RX_STATE_WAIT_HEAD_1,  // 状态 1: 等待 0x4D
    RX_STATE_RECEIVING_DATA  // 状态 2: 接收数据体
} Pm25RxState_t;


/**
 * @brief 串口数据处理 (健壮的状态机版本)
 * @note 此函数在 ISR (中断服务程序) 中调用
 * @param data 刚从串口接收到的单个字节
 */
static void ProcUartData(uint8_t data)
{
    
    static Pm25RxState_t s_rxState = RX_STATE_WAIT_HEAD_0;
    static uint8_t s_dataIndex = 0; 

    // [!] 解决竞态条件时应取消注释此行
    // if (g_pktRcvd) { return; } 

    switch (s_rxState)
    {
        case RX_STATE_WAIT_HEAD_0: // 状态 0: 等待 0x42
            if (data == FRAME_HEAD_0)
            {
                // 找到了 0x42
                g_rcvDataBuf[0] = data;           // 存入索引 0
                s_dataIndex = 1;                  // 下次写入索引 1
                s_rxState = RX_STATE_WAIT_HEAD_1; // 切换到下一个状态
            }
            // 如果不是 0x42，什么也不做，保持在状态 0
            break;
        
        case RX_STATE_WAIT_HEAD_1: // 状态 1: 等待 0x4D
            if (data == FRAME_HEAD_1)
            {
                // 找到了 0x4D
                g_rcvDataBuf[s_dataIndex] = data; // 存入索引 1
                s_dataIndex++;                    // 下次写入索引 2
                s_rxState = RX_STATE_RECEIVING_DATA; // 切换到接收数据状态
            }
            else if (data == FRAME_HEAD_0) // 特殊情况: (0x42, 0x42)
            {
                // 连续两个 0x42，第一个被覆盖，重新开始
                g_rcvDataBuf[0] = data;
                s_dataIndex = 1;
                s_rxState = RX_STATE_WAIT_HEAD_1; // 保持在状态 1
            }
            else
            {
                // 错误 (例如 0x42, 0xFE)，重置状态机
                s_rxState = RX_STATE_WAIT_HEAD_0;
                s_dataIndex = 0;
            }
            break;
            
        case RX_STATE_RECEIVING_DATA: // 状态 2: 接收数据体
            g_rcvDataBuf[s_dataIndex] = data; // 存入 (索引 2...31)
            s_dataIndex++;

            if (s_dataIndex == PACKET_DATA_LEN)
            {
                // 接收完毕
                g_pktRcvd = true; // [!] 竞态条件点
                s_rxState = RX_STATE_WAIT_HEAD_0; // 重置状态机，准备下一包
                s_dataIndex = 0;
            }
            break;

        default: // 异常情况，强制重置
            s_rxState = RX_STATE_WAIT_HEAD_0;
            s_dataIndex = 0;
            break;
    }
}


// =========================================================
// 4. 公共 (Public API) 函数实现
// =========================================================

/**
 * @brief PM2.5 传感器硬件初始化 (总入口)
 */
void Pm25DrvInit(void)
{
	Pm25UartGpioInit();
	Pm25UartPeriphInit(9600); // 默认波特率 9600
	Pm25PowerInit();
    TurnOnPm25Power();        // 默认开启电源
}

/**
 * @brief 开启 PM2.5 传感器电源
 */
void TurnOnPm25Power(void)
{
	PM25_POWER_ENABLE();
}

/**
 * @brief 关闭 PM2.5 传感器电源
 */
void TurnOffPm25Power(void)
{
	PM25_POWER_DISABLE();
}

/**
 * @brief 获取 PM2.5 传感器数据
 * @param sensorData (输出) 指向用于存储数据的结构体
 * @return bool true=数据有效, false=数据无效
 */
bool GetPm25Data(Pm25SensorData_t *sensorData)
{
	if (g_pm25IsOk)
	{
		memcpy(sensorData, &g_sensorData, sizeof(g_sensorData));
		return true;
	}
	return false;
}

/**
 * @brief PM2.5 驱动主处理函数
 * @note 必须在主循环 (或定时任务) 中周期性调用
 */
void Pm25DrvProc(void)
{
	static uint64_t s_lastSysTime = 0;

    // [!] 竞态条件点
	if (!g_pktRcvd)
	{
		// 没有收到新数据包
		if (GetSysRunTime() - s_lastSysTime > REPLY_TIMEOUT)
		{
			// 检查超时
			g_pm25IsOk = false;
		}
		return;
	}
    
    // [!] 竞态条件点: 如果在 g_pktRcvd=false 执行前发生中断，
    // ISR 设置的 g_pktRcvd=true 将被覆盖，导致丢包
	g_pktRcvd = false;
	s_lastSysTime = GetSysRunTime();
	
    // 1. 校验和检查
    // [!] 竞态条件点: 如果在 CalSum 执行时发生中断，
    // g_rcvDataBuf 可能会被 ISR 写入新数据，导致数据撕裂
    uint16_t checksum_calc = CalSum(g_rcvDataBuf, PKT_CHECKSUM_CALC_LEN);
    uint16_t checksum_recv = BE_BufToU16(&g_rcvDataBuf[PKT_OFFSET_CHECKSUM_H]);
    
	if (checksum_calc != checksum_recv)
	{
		// 校验和失败
        DBG_Warning("PM2.5 Checksum error!\n");
		return;
	}
	
    // 2. 数据解析 (使用宏定义)
    // [!] 竞态条件点: 解析期间 g_rcvDataBuf 也可能被 ISR 污染
	g_sensorData.pm1p0Conc = BE_BufToU16(&g_rcvDataBuf[PKT_OFFSET_PM1P0_CONC_H]);
	g_sensorData.pm2p5Conc = BE_BufToU16(&g_rcvDataBuf[PKT_OFFSET_PM2P5_CONC_H]);
	g_sensorData.pm10Conc  = BE_BufToU16(&g_rcvDataBuf[PKT_OFFSET_PM10_CONC_H]);
	g_sensorData.pm0p3Num  = BE_BufToU16(&g_rcvDataBuf[PKT_OFFSET_PM0P3_NUM_H]);
	g_sensorData.pm0p5Num  = BE_BufToU16(&g_rcvDataBuf[PKT_OFFSET_PM0P5_NUM_H]);
	g_sensorData.pm1p0Num  = BE_BufToU16(&g_rcvDataBuf[PKT_OFFSET_PM1P0_NUM_H]);
	g_sensorData.pm2p5Num  = BE_BufToU16(&g_rcvDataBuf[PKT_OFFSET_PM2P5_NUM_H]);
	g_sensorData.pm5p0Num  = BE_BufToU16(&g_rcvDataBuf[PKT_OFFSET_PM5P0_NUM_H]);
	g_sensorData.pm10Num   = BE_BufToU16(&g_rcvDataBuf[PKT_OFFSET_PM10_NUM_H]);

    // 3. 数据限幅 (可选)
	if (g_sensorData.pm2p5Conc > 999)
	{
		g_sensorData.pm2p5Conc = 999;
	}
	if (g_sensorData.pm1p0Conc > 999)
	{
		g_sensorData.pm1p0Conc = 999;
	}
	if (g_sensorData.pm10Conc > 999)
	{
		g_sensorData.pm10Conc = 999;
	}

    // 4. 标记数据有效
	g_pm25IsOk = true;
}

/**
 * @brief 根据 PM2.5 浓度值获取空气质量等级
 * @param pm2p5Conc PM2.5 浓度
 * @return AirQualityLevel_t 空气质量等级
 */
AirQualityLevel_t GetPm25Level(uint16_t pm2p5Conc)
{
	if (pm2p5Conc <= 35)
    {
		return EXCELLENT;
	}
	else if (pm2p5Conc <= 75)
    {
		return GOOD;
	}			
	else if (pm2p5Conc <= 115)
    {
		return MILD;
	}			
	else if (pm2p5Conc <= 150)
    {
		return MODERATE;
	}
	else if (pm2p5Conc <= 250)
    {
		return SEVERE;
	}
	else
	{
		return  TERRIBLE;
	}
}

/**
 * @brief PM2.5 驱动测试函数 (用于 RTT/Debug)
 */
void Pm25DrvTest(void)
{
	Pm25SensorData_t sensorData;
	if (!GetPm25Data(&sensorData))
	{
		DBG_Warning("pm25 sensor is not working!\n");
		return;
	}
	DBG_log("pm2p5Conc is %d\n", sensorData.pm2p5Conc);
}

// =========================================================
// 5. 中断服务 routines (ISRs)
// =========================================================

/**
 * @brief 串口0 (USART0) 中断服务函数
 */
void PM25_USART_IRQHandler(void)
{
	if (usart_interrupt_flag_get(PM25_USART_PERIPH, USART_INT_FLAG_RBNE) != RESET)
	{
		// 清除 RBNE 标志 (GD 库建议手动清除)
		usart_interrupt_flag_clear(PM25_USART_PERIPH, USART_INT_FLAG_RBNE);
        
        // 读取数据
		uint8_t uData = (uint8_t)usart_data_receive(PM25_USART_PERIPH);
        
        // 送入状态机
		ProcUartData(uData);
	}
    // (可以添加对 ORE, FE, NE 等其他中断标志的处理)
}