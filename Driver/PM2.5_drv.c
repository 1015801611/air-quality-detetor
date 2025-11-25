/**
 * @file    PM2.5_drv.c
 * @brief   PM2.5 传感器驱动 (融合版：高内聚架构 + 简单接收逻辑)
 * @details 移除了过度的预热保护，采用“即收即用”策略，修复 Error 问题。
 */

#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include "gd32f30x.h"
#include "PM2.5_drv.h"
#include "systick.h" 

/* ==========================================================================
 * 配置宏
 * ========================================================================== */
#define FRAME_HEAD_0        0x42  
#define FRAME_HEAD_1        0x4D
#define PACKET_DATA_LEN     32  
#define REPLY_TIMEOUT       5000   // 放宽超时判定到 5秒

/* 硬件定义 */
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

#define PM25_POWER_ENABLE()    gpio_bit_set(PM25_PWR_GPIO_PORT, PM25_PWR_GPIO_PIN)
#define PM25_POWER_DISABLE()   gpio_bit_reset(PM25_PWR_GPIO_PORT, PM25_PWR_GPIO_PIN)

/* ==========================================================================
 * 变量
 * ========================================================================== */
// 接收缓冲区
static uint8_t       s_rxBuf[PACKET_DATA_LEN];      
static uint8_t       s_rxIndex = 0; // 接收索引
static volatile bool s_isPktRcvd = false;

// 数据对象
static Pm25SensorData_t s_sensorData = {0}; 
static bool             s_isDeviceOnline = false; // 只要收到过一次有效包，就认为在线           
static bool             s_isSleeping = false;             
static uint64_t         s_lastRxTime = 0;         // 上次收到数据的时间

// 历史记录
static Pm25HistoryData_t s_historyBuf[PM25_HISTORY_LEN];
static uint8_t           s_historyWriteIdx = 0;         
static uint8_t           s_historyCount = 0;            

/* 辅助函数声明 */
static void _Pm25_UartGpioInit(void);
static void _Pm25_UartPeriphInit(uint32_t baudRate);
static void _Pm25_PowerInit(void);
static void _Pm25_SaveToHistory(const Pm25SensorData_t *currData);
static uint16_t _Pm25_CalChecksum(const uint8_t *data, uint32_t len);

/* ==========================================================================
 * API 实现
 * ========================================================================== */

void Pm25_Init(void)
{
    _Pm25_UartGpioInit();
    _Pm25_UartPeriphInit(9600);
    _Pm25_PowerInit();
    Pm25_Wakeup(); 
}

void Pm25_Wakeup(void)
{
    PM25_POWER_ENABLE();
    s_isSleeping = false;
    // 重置接收状态
    s_rxIndex = 0;
    s_isPktRcvd = false;
    s_lastRxTime = Systick_GetRunTime_ms(); // 重置超时计时基准
}

void Pm25_Sleep(void)
{
    PM25_POWER_DISABLE();
    s_isSleeping = true;
    s_isDeviceOnline = false;
}

pm25_status_t Pm25_GetData(Pm25SensorData_t *sensorData)
{
    if (s_isSleeping) return PM25_SLEEPING;
    
    // 检查超时：当前时间 - 上次收到时间 > 超时阈值
    if ((Systick_GetRunTime_ms() - s_lastRxTime) > REPLY_TIMEOUT)
    {
        s_isDeviceOnline = false;
        return PM25_ERROR_TIMEOUT;
    }

    // 如果设备在线，直接返回数据
    if (s_isDeviceOnline)
    {
        if (sensorData != NULL)
        {
            memcpy(sensorData, &s_sensorData, sizeof(s_sensorData));
        }
        return PM25_OK;
    }

    // 如果还没有超时，也没有在线（说明正在等待第一包数据）
    return PM25_WARMING_UP;
}

uint8_t Pm25_GetHistory(Pm25HistoryData_t *pBuf, uint8_t maxLen)
{
    if (pBuf == NULL || s_historyCount == 0) return 0;
    
    uint8_t count = (s_historyCount < maxLen) ? s_historyCount : maxLen;
    uint8_t readIdx = (s_historyCount < PM25_HISTORY_LEN) ? 0 : s_historyWriteIdx; 
    
    for (uint8_t i = 0; i < count; i++)
    {
        pBuf[i] = s_historyBuf[readIdx];
        readIdx++;
        if (readIdx >= PM25_HISTORY_LEN) readIdx = 0;
    }
    return count;
}

void Pm25_Poll(void)
{
    static uint64_t s_lastSaveTime = 0;     
    
    // 如果标志位没置位，直接退出
    if (!s_isPktRcvd) return;

    // --- 进入数据解析 ---
    // 1. 关中断保护
    nvic_irq_disable(PM25_USART_IRQn); 
    
    // 2. 校验和计算
    uint16_t checksumCalc = _Pm25_CalChecksum(s_rxBuf, PACKET_DATA_LEN - 2);
    uint16_t checksumRecv = (uint16_t)((s_rxBuf[PACKET_DATA_LEN - 2] << 8) | s_rxBuf[PACKET_DATA_LEN - 1]);
    
    bool isChecksumOk = (checksumCalc == checksumRecv);
    
    // 3. 只有校验成功才更新数据
    if (isChecksumOk)
    {
        // 更新数据
        s_sensorData.pm1p0Conc = (uint16_t)((s_rxBuf[4] << 8) | s_rxBuf[5]);
        s_sensorData.pm2p5Conc = (uint16_t)((s_rxBuf[6] << 8) | s_rxBuf[7]);
        s_sensorData.pm10Conc  = (uint16_t)((s_rxBuf[8] << 8) | s_rxBuf[9]);
        s_sensorData.pm0p3Num  = (uint16_t)((s_rxBuf[16] << 8) | s_rxBuf[17]);

        // 标记状态
        s_isDeviceOnline = true;
        s_lastRxTime = Systick_GetRunTime_ms(); // 更新心跳时间
        
        // 历史记录 (每分钟存一次)
        if (Systick_GetRunTime_ms() - s_lastSaveTime >= 60000)
        {
            _Pm25_SaveToHistory(&s_sensorData);
            s_lastSaveTime = Systick_GetRunTime_ms();
        }
    }

    // 4. 清除标志位，开中断，准备接收下一包
    s_isPktRcvd = false; 
    s_rxIndex = 0; 
    nvic_irq_enable(PM25_USART_IRQn, 0, 0);
}

AirQualityLevel_t Pm25_GetAirQualityLevel(uint16_t pm2p5Conc)
{
    if (pm2p5Conc <= 35)       return EXCELLENT;
    else if (pm2p5Conc <= 75)  return GOOD;            
    else if (pm2p5Conc <= 115) return MILD;            
    else if (pm2p5Conc <= 150) return MODERATE;
    else if (pm2p5Conc <= 250) return SEVERE;
    else                       return TERRIBLE;
}

void Pm25_Test(void){}

/* ==========================================================================
 * 中断及底层
 * ========================================================================== */
void PM25_USART_IRQHandler(void)
{
    if (usart_interrupt_flag_get(PM25_USART_PERIPH, USART_INT_FLAG_RBNE) != RESET)
    {
        usart_interrupt_flag_clear(PM25_USART_PERIPH, USART_INT_FLAG_RBNE);
        
        uint8_t uData = (uint8_t)usart_data_receive(PM25_USART_PERIPH);
        
        if (s_isPktRcvd) return; 

        s_rxBuf[s_rxIndex++] = uData;

        switch (s_rxIndex)
        {
            case 1: // 检查帧头0
                if (s_rxBuf[0] != FRAME_HEAD_0) s_rxIndex = 0;
                break;
            case 2: // 检查帧头1
                if (s_rxBuf[1] != FRAME_HEAD_1) s_rxIndex = 0;
                break;
            case PACKET_DATA_LEN: // 接收完毕
                s_isPktRcvd = true;
                s_rxIndex = 0; 
                break;
            default:
                if (s_rxIndex >= PACKET_DATA_LEN) s_rxIndex = 0;
                break;
        }
    }
}

static uint16_t _Pm25_CalChecksum(const uint8_t *data, uint32_t len){
    uint16_t sum = 0;
    for (uint16_t i = 0; i < len; i++) sum += data[i];
    return sum;
}

static void _Pm25_SaveToHistory(const Pm25SensorData_t *currData){
    s_historyBuf[s_historyWriteIdx].pm2p5Conc = currData->pm2p5Conc;
    s_historyBuf[s_historyWriteIdx].pm10Conc  = currData->pm10Conc;
    s_historyWriteIdx++;
    if (s_historyWriteIdx >= PM25_HISTORY_LEN) s_historyWriteIdx = 0; 
    if (s_historyCount < PM25_HISTORY_LEN) s_historyCount++;
}

static void _Pm25_UartGpioInit(void){
    rcu_periph_clock_enable(PM25_TX_GPIO_RCU);
    gpio_init(PM25_TX_GPIO_PORT, GPIO_MODE_AF_PP, GPIO_OSPEED_10MHZ, PM25_TX_GPIO_PIN);
    // 使用 IPU 或 Floating 均可，这里用 IPU 兼容大多数情况
    gpio_init(PM25_RX_GPIO_PORT, GPIO_MODE_IPU, GPIO_OSPEED_10MHZ, PM25_RX_GPIO_PIN);
}

static void _Pm25_UartPeriphInit(uint32_t baudRate){
    rcu_periph_clock_enable(PM25_USART_RCU);
    usart_deinit(PM25_USART_PERIPH);
    usart_baudrate_set(PM25_USART_PERIPH, baudRate);
    usart_transmit_config(PM25_USART_PERIPH, USART_TRANSMIT_ENABLE);
    usart_receive_config(PM25_USART_PERIPH, USART_RECEIVE_ENABLE);
    usart_interrupt_enable(PM25_USART_PERIPH, USART_INT_RBNE);
    nvic_irq_enable(PM25_USART_IRQn, 0, 0); 
    usart_enable(PM25_USART_PERIPH);
}

static void _Pm25_PowerInit(void){
    rcu_periph_clock_enable(PM25_PWR_GPIO_RCU);                             
    gpio_init(PM25_PWR_GPIO_PORT, GPIO_MODE_OUT_PP, GPIO_OSPEED_50MHZ, PM25_PWR_GPIO_PIN);                        
}