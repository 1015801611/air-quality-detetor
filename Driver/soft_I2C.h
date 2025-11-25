#ifndef __SOFT_I2C_H__
#define __SOFT_I2C_H__

#include <stdint.h>
#include "gd32f30x.h"

/* * ============================================================
 * 1. 硬件引脚配置
 * ============================================================
 */
#define SOFT_I2C_RCU      RCU_GPIOA
#define SOFT_I2C_PORT     GPIOA
#define SOFT_I2C_SCL_PIN  GPIO_PIN_5
#define SOFT_I2C_SDA_PIN  GPIO_PIN_4

/* * ============================================================
 * 2. 状态码定义 (改为枚举)
 * ============================================================
 */

/**
 * @brief I2C 驱动状态码
 * @note  使用枚举可方便调试器显示具体错误名称
 */
typedef enum 
{
    I2C_OK           = 0x00, /**< 操作成功 (ACK) */
    I2C_ACK_ERROR    = 0x01, /**< 发生错误: 收到 NACK 或无响应 */
    I2C_BUS_BUSY     = 0x02, /**< 发生错误: 总线忙/SCL被拉低超时 */
    I2C_TIMEOUT      = 0x03  /**< 发生错误: 其他超时 */
} i2c_status_t;


/* i2c_read_byte 的参数宏 */
#define I2C_SEND_ACK     0
#define I2C_SEND_NACK    1

/* * ============================================================
 * 3. API 函数声明
 * ============================================================
 */

void soft_i2c_gpio_config(void);

/* 更新返回类型为 i2c_status_t */
i2c_status_t i2c_start(void);
i2c_status_t i2c_stop(void);
i2c_status_t i2c_send_byte(uint8_t data);
i2c_status_t i2c_read_byte(uint8_t *data, uint8_t ack_type);

void i2c_bus_recovery(void);

#endif /* __SOFT_I2C_H__ */