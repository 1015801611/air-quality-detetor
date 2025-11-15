// gpio_key.h
#ifndef GPIO_KEY_H
#define GPIO_KEY_H
#include <stdint.h>
// 现在直接依赖于具体的标准库
// 按键只使用GPIO触发，后续如果想实现I2C的按键驱动可以更改代码架构
#include "gd32f30x.h" 
#include <stdint.h>
/*
 * 1. 行为抽象：定义一个“事件回调”的函数指针类型
 */
typedef void (*gpio_key_event_callback_t)(void *user_data);

typedef struct
{
    // --- 1. 配置数据 (在 "后期" 绑定) ---
    uint32_t gpio_periph;   // 例如: GPIOA
    uint32_t pin;          // 例如: GPIO_PIN_0
    uint8_t active_level; // 0 = 低电平有效, 1 = 高电平有效
    gpio_key_event_callback_t on_press;         //按下事件
    gpio_key_event_callback_t on_release;       // 释放事件
    gpio_key_event_callback_t on_double_click;  //双击事件
    uint16_t _multi_click_counter; //多击定时器
    uint8_t  _click_count;         //点击计数器

    void *user_data;      // 传递给回调的自定义数据
     // --- “内部”数据 (对用户隐藏) ---
    uint8_t _state;             // 内部状态机状态
    uint16_t _debounce_counter;// 内部抖动计数器

} gpio_key_t;

/**
 * @brief 初始化一个 GPIO 按键对象
 * @param key 指向要被初始化的 key_t 结构体
 * @param port 具体的 GPIO 端口 (例如 GPIOA)
 * @param pin  具体的 GPIO 引脚 (例如 GPIO_PIN_0)
 * @param active_level 0=低电平有效, 1=高电平有效
 */
void gpio_key_init(gpio_key_t *key,
                   uint32_t gpio_periph,
                   uint32_t pin,
                   uint8_t active_level);
// 注册事件回调
void gpio_key_register_on_press(gpio_key_t *key, gpio_key_event_callback_t cb, void *user_data);

// 核心逻辑：必须被周期性调用 (例如在1ms的定时器中断里)
void gpio_key_scan_tick(gpio_key_t *key);

#endif