/**
 * @file    key_drv.h
 * @brief   [Driver层] 按键状态机驱动头文件
 * @author  Brav
 * @date    2025-11-24
 */

#ifndef _KEY_DRV_H_
#define _KEY_DRV_H_

#include <stdint.h>
#include <stdbool.h>

/** @brief 按键回调函数类型 */
typedef void (*KeyCallback_t)(void *arg);

/** * @brief 按键控制对象结构体 
 * @note  不需要了解内部成员，仅需定义变量传参即可
 */
typedef struct {
    // --- 硬件配置 ---
    uint32_t port;          // GPIO端口 (e.g. GPIOC)
    uint32_t pin;           // GPIO引脚 (e.g. GPIO_PIN_4)
    uint8_t  activeLevel;   // 有效电平 (0=低电平有效, 1=高电平有效)
    
    // --- 内部状态变量 ---
    uint8_t  state;             // 当前状态机状态
    uint32_t ticks;             // 通用计时器
    uint8_t  clickCount;        // 连击次数计数
    uint32_t doubleClickTicks;  // 双击等待计时器
    
    // --- 回调函数 ---
    KeyCallback_t cbClick;      // 单击回调
    KeyCallback_t cbDouble;     // 双击回调
    KeyCallback_t cbLong;       // 长按回调
    void *arg;                  // 回调参数
} Key_t;

/**
 * @brief  初始化按键对象
 * @param  key: 按键对象指针
 * @param  port: GPIO端口 (如 GPIOC)
 * @param  pin: GPIO引脚 (如 GPIO_PIN_4)
 * @param  activeLevel: 按下时的电平 (0或1)
 */
void Key_Init(Key_t *key, uint32_t port, uint32_t pin, uint8_t activeLevel);

/**
 * @brief  注册按键事件回调
 * @param  key: 按键对象指针
 * @param  cbClick: 单击处理函数
 * @param  cbDouble: 双击处理函数
 * @param  cbLong: 长按处理函数
 */
void Key_Register_Callbacks(Key_t *key, KeyCallback_t cbClick, KeyCallback_t cbDouble, KeyCallback_t cbLong);

/**
 * @brief  按键状态机扫描
 * @note   需在定时任务中周期性调用 (推荐 20ms)
 * @param  key: 按键对象指针
 * @param  cycleMs: 调用此函数的周期 (ms)
 */
void Key_Scan(Key_t *key, uint32_t cycleMs);

#endif /* _KEY_DRV_H_ */