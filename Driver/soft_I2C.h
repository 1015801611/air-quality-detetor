/*
 * soft_i2c.h
 *
 * 描述:
 * 基于 GD32 (PA4=SDA, PA5=SCL) 的软件模拟 I2C 驱动。
 * - 使用开漏 (Open-Drain) 模式, 符合I2C电气标准。
 * - 包含时钟拉伸 (Clock Stretching) 和超时检测, 驱动健壮。
 *
 * 依赖:
 * - gd32f30x.h
 * - delay.h (用于 DelayNus 和超时计算)
 * - SEGGER_RTT.h (仅 i2c_test_and_print_ack 函数需要)
 */

#ifndef __SOFT_I2C_H__
#define __SOFT_I2C_H__

#include <stdint.h>
#include "gd32f30x.h"

/* * I2C 操作返回的状态码 
 * 
 */
#define I2C_OK           0x00 // 操作成功
#define I2C_ACK_ERROR    0x01 // 未收到ACK
#define I2C_BUS_BUSY     0x02 // 总线忙 (SCL或SDA被拉低超时)
#define I2C_TIMEOUT      0x03 // 通用超时

/* i2c_read_byte() 函数的参数 */
#define I2C_SEND_ACK     0
#define I2C_SEND_NACK    1


/**
 * @brief 初始化 I2C 使用的 GPIO 引脚 (PA4, PA5)
 * @brief (配置为开漏输出模式)
 */
void soft_i2c_gpio_config(void);

/**
 * @brief 发送 I2C 起始信号
 * @return I2C_OK (0) 或 I2C_BUS_BUSY (2)
 */
uint8_t i2c_start(void);

/**
 * @brief 发送 I2C 停止信号
 * @return I2C_OK (0) 或 I2C_BUS_BUSY (2)
 */
uint8_t i2c_stop(void);

/**
 * @brief 发送一个字节的数据
 * @param data: 8位数据
 * @return I2C_OK (0), I2C_ACK_ERROR (1) 或 I2C_BUS_BUSY (2)
 */
uint8_t i2c_send_byte(uint8_t data);

/**
 * @brief 读取一个字节的数据
 * @param data: 用于存储读到数据的指针
 * @param send_ack: 
 * - I2C_SEND_ACK (0): 读完后发送ACK (表示还要继续读)
 * - I2C_SEND_NACK (1): 读完后发送NACK (表示这是最后一个)
 * @return I2C_OK (0) 或 I2C_BUS_BUSY (2)
 */
uint8_t i2c_read_byte(uint8_t *data, uint8_t send_ack);
/**
 * @brief 【测试函数】测试I2C设备响应, 并通过 RTT 打印结果
 * @param slave_addr: 7位的I2C从机地址
 */
void i2c_test_and_print_ack(uint8_t slave_addr);


#endif /* __SOFT_I2C_H__ */