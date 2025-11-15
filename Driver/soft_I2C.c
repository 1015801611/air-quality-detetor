/*
 * soft_i2c.c
 *
 * 描述: 软件 I2C 驱动的实现。
 */
 
#include "soft_I2C.h"
#include "delay.h" // 依赖 DWT 和 SysTick

/* J-Link RTT 打印 (用于测试函数) */
#include "SEGGER_RTT.h"

/* * 驱动配置 
 */
#define I2C_PORT    GPIOA
#define SCL_PIN     GPIO_PIN_5
#define SDA_PIN     GPIO_PIN_4
#define I2C_RCU     RCU_GPIOA

/* 时钟拉伸超时时间 (5000us = 5ms) */
#define I2C_SCL_STRETCH_TIMEOUT_US  5000 

/* * 核心延时 (100kHz I2C -> 周期10us, 高低电平各 5us) 
 * (基于 DWT 的高精度 us 延时)
 */
#define I2C_DELAY() DelayNus(5)


/* * 底层 GPIO 原子操作宏 
 */
#define SCL_L()     gpio_bit_reset(I2C_PORT, SCL_PIN)
#define SDA_L()     gpio_bit_reset(I2C_PORT, SDA_PIN)
#define SDA_H()     gpio_bit_set(I2C_PORT, SDA_PIN)   // 释放SDA (开漏)
#define SDA_READ()  gpio_input_bit_get(I2C_PORT, SDA_PIN)


/**
 * @brief 【私有】等待SCL引脚被释放 (变高)
 * @brief (增加了时钟拉伸的超时检测)
 * @return I2C_OK (0) = 成功拉高
 * @return I2C_BUS_BUSY (2) = 超时, SCL一直被拉低
 */
static uint8_t i2c_scl_wait_high(void)
{
    uint32_t tickStart;
    uint32_t wait_ticks;

    /* 1. 释放SCL总线 (由上拉电阻拉高) */
    gpio_bit_set(I2C_PORT, SCL_PIN);
    
    /* 2. 计算超时需要等待的DWT节拍数 */
    /* (g_sysClock / 1000000) = 1us 的节拍数 */
    /* 注意: 依赖 delay.c 中定义的全局 g_sysClock */
    wait_ticks = (uint32_t)(I2C_SCL_STRETCH_TIMEOUT_US * (GetSysClock()/ 1000000.0f));
    
    /* 3. 获取当前DWT节拍 */
    tickStart = DWT->CYCCNT;

    /* 4. 等待 SCL 变高, 或者超时 */
    while (gpio_input_bit_get(I2C_PORT, SCL_PIN) == RESET)
    {
        /* 检查是否超时 */
        if ((DWT->CYCCNT - tickStart) > wait_ticks)
        {
            /* 超时! SCL总线被卡住 */
            return I2C_BUS_BUSY; 
        }
    }
    
    /* SCL 成功变高 */
    return I2C_OK;
}

/**
***********************************************************
* @brief I2C GPIO 初始化
***********************************************************
*/
void soft_i2c_gpio_config(void)
{
    /* 1. 开启 GPIOA 的时钟 */
    rcu_periph_clock_enable(I2C_RCU);
    
    /* 2. 配置 PA4 (SDA) 和 PA5 (SCL) 为开漏输出模式 */
    gpio_init(I2C_PORT, GPIO_MODE_OUT_OD, GPIO_OSPEED_50MHZ, SDA_PIN | SCL_PIN);

    /* 3. 确保总线在初始状态下是空闲的 (SCL=H, SDA=H) */
    gpio_bit_set(I2C_PORT, SDA_PIN); // 释放 SDA
    gpio_bit_set(I2C_PORT, SCL_PIN); // 释放 SCL
}

/**
***********************************************************
* @brief I2C 起始信号
***********************************************************
*/
uint8_t i2c_start(void)
{
    SDA_H(); // 确保SDA在高电平
    
    /* 等待SCL变高, 检查总线是否空闲 (带超时) */
    if (i2c_scl_wait_high() != I2C_OK)
    {
        return I2C_BUS_BUSY;
    }
    
    I2C_DELAY();
    SDA_L(); // SDA拉低
    I2C_DELAY();
    SCL_L(); // 钳住总线，准备发送数据
    return I2C_OK;
}

/**
***********************************************************
* @brief I2C 停止信号
***********************************************************
*/
uint8_t i2c_stop(void)
{
    SDA_L(); // 确保SDA在低电平
    I2C_DELAY();
    
    /* 等待SCL变高, 准备发送停止位 (带超时) */
    if (i2c_scl_wait_high() != I2C_OK)
    {
        /* 即使SCL超时, 也要尝试释放SDA (尽力恢复总线) */
        SDA_H();
        return I2C_BUS_BUSY;
    }
    
    I2C_DELAY();
    SDA_H(); // SDA拉高
    I2C_DELAY();
    return I2C_OK;
}

/**
***********************************************************
* @brief 发送一个字节
***********************************************************
*/
uint8_t i2c_send_byte(uint8_t data)
{
    uint8_t i;
    
    for(i = 0; i < 8; i++)
    {
        SCL_L();//拉低时钟线准备发送数据
        I2C_DELAY();
    // 目的：这是 SCL 低电平时间(t_LOW) 的一部分。
    // I2C规范定义了t_LOW必须有一个最小持续时间（例如100kHz模式下为 4.7us）。
    // 这个延时就是为了确保 SCL 保持低电平足够长的时间。    
        if(data & 0x80)
            SDA_H();
        else
            SDA_L();
        
        data <<= 1;
        I2C_DELAY();
    // 目的：
    // a) 确保数据在SCL变高之前已经稳定。这满足了 "数据建立时间" (t_SU;DAT) 的要求。
    // b) 这也是 t_LOW 的另一部分。
    // 结合第2步的延时，SCL的总低电平时间 t_LOW ≈ 5us + 5us = 10us。
        
        /* SCL拉高, 等待从机读取 (带超时) */
        if (i2c_scl_wait_high() != I2C_OK)
        {
            return I2C_BUS_BUSY;
        }
        
        I2C_DELAY();
    }

    /* 检查 ACK/NACK */
    SCL_L();
    SDA_H(); // 主机释放SDA
    I2C_DELAY();
    
    /* SCL拉高, 等待从机发送ACK (带超时) */
    if (i2c_scl_wait_high() != I2C_OK)
    {
        return I2C_BUS_BUSY;
    }
    
    I2C_DELAY();
    uint8_t ack = (SDA_READ() == SET) ? I2C_ACK_ERROR : I2C_OK;

    SCL_L(); // 完成ACK检查
    return ack;
}

/**
***********************************************************
* @brief 读取一个字节
***********************************************************
*/
uint8_t i2c_read_byte(uint8_t *data, uint8_t send_ack)
{
    uint8_t i;
    *data = 0;

    SDA_H(); // 主机释放SDA，准备接收

    for(i = 0; i < 8; i++)
    {
        SCL_L();
        I2C_DELAY();
        
        /* SCL拉高, 等待从机发送数据 (带超时) */
        if (i2c_scl_wait_high() != I2C_OK)
        {
            return I2C_BUS_BUSY;
        }
        
        I2C_DELAY();
        
        *data <<= 1;
        if(SDA_READ() == SET)
        {
            *data |= 0x01;
        }
    }

    /* 发送 ACK (I2C_SEND_ACK) 或 NACK (I2C_SEND_NACK) */
    SCL_L();
    I2C_DELAY();
    if(send_ack == I2C_SEND_NACK)
        SDA_H(); // NACK
    else
        SDA_L(); // ACK
    
    I2C_DELAY();
    
    /* SCL拉高, 让从机读取ACK/NACK (带超时) */
    if (i2c_scl_wait_high() != I2C_OK)
    {
        return I2C_BUS_BUSY;
    }
    
    I2C_DELAY();
    SCL_L(); // 钳住总线
    
    return I2C_OK;}

/**
***********************************************************
* @brief 【测试函数】
***********************************************************
*/
void i2c_test_and_print_ack(uint8_t slave_addr)
{
    uint8_t status;
    uint8_t device_addr_write = (slave_addr << 1) | 0x00;

    /* * RTT 已经在 main() 中通过 SEGGER_RTT_Init() 初始化
     * 使用 SEGGER_RTT_printf(通道, 格式, ...);
     * 通道 0 是 J-Link RTT Viewer 默认监听的通道。
     */
    SEGGER_RTT_printf(0, "Testing I2C device at 7-bit address: 0x%02X ...\r\n", slave_addr);

    /* 1. 发送起始信号 */
    status = i2c_start();
    if (status != I2C_OK)
    {
        SEGGER_RTT_printf(0, "  [FAILURE] I2C_Start() failed. Bus Busy? (Code: %d)\r\n", status);
        i2c_stop(); // 尝试重置总线
        return;
    }

    /* 2. 发送设备地址 */
    status = i2c_send_byte(device_addr_write);
    
    /* 3. 发送停止信号 */
    i2c_stop();
    
    /* 4. 根据状态打印结果 */
    switch (status)
    {
        case I2C_OK:
            SEGGER_RTT_printf(0, "  [SUCCESS] Device responded with ACK!\r\n");
            break;
        case I2C_ACK_ERROR:
            SEGGER_RTT_printf(0, "  [FAILURE] Device did not respond (NACK).\r\n");
            break;
        case I2C_BUS_BUSY:
            SEGGER_RTT_printf(0, "  [FAILURE] I2C_Send_Byte() failed. Bus Busy? (Code: %d)\r\n", status);
            break;
        default:
            SEGGER_RTT_printf(0, "  [FAILURE] Unknown error (Code: %d)\r\n", status);
            break;
    }
    SEGGER_RTT_printf(0, "----------------------------------\r\n");
}