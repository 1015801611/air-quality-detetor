/*
 * soft_i2c.c
 *
 * 描述: 软件 I2C 驱动实现 (增强版)
 */
 
#include "soft_I2C.h"
#include "delay.h" 
#include "systick.h"

/* * 时钟拉伸超时 (5ms)
 * 针对 SHT20 等带有时钟拉伸功能的传感器
 */
#define I2C_SCL_STRETCH_TIMEOUT_US  5000 

/* * 核心延时控制
 * delay_us(5) -> 周期约 10us -> 频率约 100kHz
 */
#define I2C_DELAY() Delay_Us(5)


/* GPIO 原子操作宏 (使用 Header 中定义的宏) */
#define SCL_L()     gpio_bit_reset(SOFT_I2C_PORT, SOFT_I2C_SCL_PIN)
#define SDA_L()     gpio_bit_reset(SOFT_I2C_PORT, SOFT_I2C_SDA_PIN)
#define SDA_H()     gpio_bit_set(SOFT_I2C_PORT, SOFT_I2C_SDA_PIN)   // 开漏模式下为释放(High-Z)
#define SDA_READ()  gpio_input_bit_get(SOFT_I2C_PORT, SOFT_I2C_SDA_PIN)


/**
 * @brief 【私有】等待 SCL 被释放 (处理时钟拉伸)
 */
static i2c_status_t i2c_scl_wait_high(void)
{
    uint32_t tickStart;
    uint32_t wait_ticks;

    /* 1. 主机尝试释放 SCL */
    gpio_bit_set(SOFT_I2C_PORT, SOFT_I2C_SCL_PIN);
    
    /* 2. 计算超时 Tick */
    wait_ticks = (uint32_t)(I2C_SCL_STRETCH_TIMEOUT_US * (Systick_GetRunTime_ms() / 1000000.0f));
    tickStart = DWT->CYCCNT;

    /* 3. 循环检测 SCL 电平 */
    while (gpio_input_bit_get(SOFT_I2C_PORT, SOFT_I2C_SCL_PIN) == RESET)
    {
        if ((DWT->CYCCNT - tickStart) > wait_ticks)
        {
            return I2C_BUS_BUSY; // 超时，从机一直拉低 SCL
        }
    }
    
    return I2C_OK;
}


/**
 * @brief 【新增】I2C 总线死锁恢复序列 (9 Clocks)
 * @note  解决从机在发送数据位 0 时意外复位导致 SDA 锁死的问题
 */
void i2c_bus_recovery(void)
{
    /* 1. 临时配置 SCL 为推挽输出, SDA 为浮空输入 */
    gpio_init(SOFT_I2C_PORT, GPIO_MODE_OUT_PP, GPIO_OSPEED_50MHZ, SOFT_I2C_SCL_PIN);
    gpio_init(SOFT_I2C_PORT, GPIO_MODE_IN_FLOATING, GPIO_OSPEED_50MHZ, SOFT_I2C_SDA_PIN);
    
    /* 2. 如果 SDA 为低，说明被从机拉住了 */
    if (SDA_READ() == RESET)
    {
        /* 发送 9 个时钟脉冲，迫使从机释放 SDA */
        for (uint8_t i = 0; i < 9; i++)
        {
            gpio_bit_reset(SOFT_I2C_PORT, SOFT_I2C_SCL_PIN); // SCL Low
            Delay_Us(5);
            gpio_bit_set(SOFT_I2C_PORT, SOFT_I2C_SCL_PIN);   // SCL High
            Delay_Us(5);
            
            /* 如果在某个脉冲后 SDA 变高了，说明解锁成功，可以提前退出 */
            if (SDA_READ() == SET) break;
        }
    }
    
    /* 3. 发送一个 STOP 信号 (SCL=H 时 SDA 由 L->H) */
    /* 先手动模拟 STOP 序列 */
    gpio_bit_reset(SOFT_I2C_PORT, SOFT_I2C_SCL_PIN); // SCL L
    Delay_Us(5);
    
    // 这里需要 SDA 变成 Output 才能拉低，
    // 但为了代码简单，我们直接恢复成 Open-Drain 模式进行后续操作
}

/**
 * @brief 初始化 I2C GPIO
 */
void soft_i2c_gpio_config(void)
{
    rcu_periph_clock_enable(SOFT_I2C_RCU);
    
    /* 1. 先执行总线恢复检测 (防止上电时从机处于奇怪状态) */
    i2c_bus_recovery();
    
    /* 2. 正式配置为 开漏输出 (Open-Drain) */
    gpio_init(SOFT_I2C_PORT, GPIO_MODE_OUT_OD, GPIO_OSPEED_50MHZ, SOFT_I2C_SCL_PIN | SOFT_I2C_SDA_PIN);

    /* 3. 初始状态: 释放总线 (High) */
    SDA_H();
    gpio_bit_set(SOFT_I2C_PORT, SOFT_I2C_SCL_PIN);
}

/**
 * @brief 起始信号
 */
i2c_status_t i2c_start(void)
{
    SDA_H();
    if (i2c_scl_wait_high() != I2C_OK) return I2C_BUS_BUSY;
    
    I2C_DELAY();
    SDA_L();
    I2C_DELAY();
    SCL_L(); // 钳住总线
    return I2C_OK;
}

/**
 * @brief 停止信号
 */
i2c_status_t i2c_stop(void)
{
    SDA_L();
    I2C_DELAY();
    
    if (i2c_scl_wait_high() != I2C_OK)
    {
        /* 即使 SCL 超时，也尝试释放 SDA */
        SDA_H();
        return I2C_BUS_BUSY;
    }
    
    I2C_DELAY();
    SDA_H();
    I2C_DELAY();
    return I2C_OK;
}

/**
 * @brief 发送字节
 */
i2c_status_t i2c_send_byte(uint8_t data)
{
    uint8_t i;
    i2c_status_t ack_status; 
    for(i = 0; i < 8; i++)
    {
        // 准备数据
        SCL_L();
        I2C_DELAY();
        
        if(data & 0x80) SDA_H();
        else            SDA_L();
        
        data <<= 1;
        I2C_DELAY(); // 数据建立时间
        
        // 锁存数据
        if (i2c_scl_wait_high() != I2C_OK) return I2C_BUS_BUSY;
        I2C_DELAY();
    }

    /* 接收 ACK */
    SCL_L();
    SDA_H(); // 释放 SDA，交由从机控制
    I2C_DELAY();
    
    if (i2c_scl_wait_high() != I2C_OK) return I2C_BUS_BUSY;
    
    I2C_DELAY();
    // 读取 SDA 状态: 0=ACK, 1=NACK
    if (SDA_READ() == SET)
    {
        ack_status = I2C_ACK_ERROR;
    }
    else
    {
        ack_status = I2C_OK;
    }

    SCL_L(); 
    
    return ack_status; // <--- 3. 返回这个变量
}


/**
 * @brief 读取字节
 */
i2c_status_t i2c_read_byte(uint8_t *data, uint8_t ack_type)
{
    uint8_t i;
    *data = 0;

    SDA_H(); // 切换为输入模式(OD模式写1即释放)

    for(i = 0; i < 8; i++)
    {
        SCL_L();
        I2C_DELAY();
        
        if (i2c_scl_wait_high() != I2C_OK) return I2C_BUS_BUSY;
        I2C_DELAY();
        
        *data <<= 1;
        if(SDA_READ() == SET)
        {
            *data |= 0x01;
        }
    }

    /* 发送 ACK/NACK */
    SCL_L();
    I2C_DELAY();
    
    if(ack_type == I2C_SEND_NACK)
        SDA_H();
    else
        SDA_L();
    
    I2C_DELAY();
    
    if (i2c_scl_wait_high() != I2C_OK) return I2C_BUS_BUSY;
    I2C_DELAY();
    
    SCL_L();
    
    return I2C_OK;
}