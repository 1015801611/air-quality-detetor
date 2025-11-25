/**
 * @file      key_drv.c
 * @author    Brav
 * @brief     非阻塞式按键状态机驱动
 * @version   1.1
 * @date      2025-11-24
 */

#include "key_drv.h"
#include "gd32f30x.h" // [FIX] 修正了原来的拼写错误 (gd3f30x -> gd32f30x)
#include <stddef.h>   // For NULL

/*==================================================================================================
* 私有宏定义
==================================================================================================*/

// --- 状态机状态定义 ---
#define KEY_STATE_IDLE              0   // 空闲
#define KEY_STATE_DEBOUNCE          1   // 去抖动
#define KEY_STATE_PRESSED           2   // 确认按下
#define KEY_STATE_RELEASED          3   // 释放(等待连击)
#define KEY_STATE_LONG_PRESS_HELD   4   // 长按保持中

// --- 时间参数 (单位: ms) ---
#define DEBOUNCE_TIME_MS            20   // 去抖时间
#define LONG_PRESS_TIME_MS          1500 // 长按判定时间
#define DOUBLE_CLICK_WINDOW_MS      300  // 双击判定窗口 (连击间隔)

/*==================================================================================================
* 内部辅助函数
==================================================================================================*/

/**
 * @brief  读取按键硬件物理电平
 * @retval true: 按键处于有效电平状态
 */
static bool Key_Is_Active(Key_t *key)
{
    // 读取GPIO输入位
    FlagStatus bitStatus = gpio_input_bit_get(key->port, key->pin);
    
    // 比较当前电平和有效电平是否一致
    // 注意：gd32库返回的是 RESET(0) 或 SET(1)
    uint8_t level = (bitStatus == SET) ? 1 : 0;
    
    return (level == key->activeLevel);
}

/*==================================================================================================
* 公共函数实现
==================================================================================================*/

void Key_Init(Key_t *key, uint32_t port, uint32_t pin, uint8_t activeLevel)
{
    if (key == NULL) return;

    // 1. 保存硬件配置
    key->port = port;
    key->pin = pin;
    key->activeLevel = activeLevel;

    // 2. 复位所有状态变量
    key->state = KEY_STATE_IDLE;
    key->ticks = 0;
    key->clickCount = 0;
    key->doubleClickTicks = 0;

    // 3. 清空回调 (防止野指针)
    key->cbClick = NULL;
    key->cbDouble = NULL;
    key->cbLong = NULL;
    key->arg = NULL;
}

void Key_Register_Callbacks(Key_t *key, KeyCallback_t cbClick, KeyCallback_t cbDouble, KeyCallback_t cbLong)
{
    if (key == NULL) return;
    key->cbClick = cbClick;
    key->cbDouble = cbDouble;
    key->cbLong = cbLong;
}

void Key_Scan(Key_t *key, uint32_t cycleMs)
{
    if (key == NULL) return;

    bool isActive = Key_Is_Active(key);

    switch (key->state)
    {
        // --- 状态: 空闲 ---
        case KEY_STATE_IDLE:
            if (isActive) {
                key->state = KEY_STATE_DEBOUNCE;
                key->ticks = 0;
            }
            break;

        // --- 状态: 去抖动 (按下) ---
        case KEY_STATE_DEBOUNCE:
            key->ticks += cycleMs;
            if (key->ticks >= DEBOUNCE_TIME_MS) {
                if (isActive) {
                    // 去抖结束，确实按下了
                    key->state = KEY_STATE_PRESSED;
                    key->ticks = 0; 
                } else {
                    // 只是抖动，误触
                    key->state = KEY_STATE_IDLE;
                }
            }
            break;

        // --- 状态: 按住中 ---
        case KEY_STATE_PRESSED:
            if (isActive) {
                // 持续按住，计算长按时间
                key->ticks += cycleMs;
                if (key->ticks >= LONG_PRESS_TIME_MS) {
                    // 触发长按事件
                    if (key->cbLong) key->cbLong(key->arg);
                    key->state = KEY_STATE_LONG_PRESS_HELD;
                }
            } else {
                // 松开了，准备判定是单击还是双击
                key->state = KEY_STATE_RELEASED;
                key->clickCount++;
                key->doubleClickTicks = 0; // 重置双击等待计时
            }
            break;

        // --- 状态: 松开等待 (判定单击/双击) ---
        case KEY_STATE_RELEASED:
            key->doubleClickTicks += cycleMs;
            
            if (isActive) {
                // 在等待窗口期内又按下了 -> 这是一次连击的开始
                key->state = KEY_STATE_DEBOUNCE;
                key->ticks = 0;
                // 注意：这里保留了 clickCount，这样回到 PRESSED->RELEASED 后 count 会变成 2
            }
            else {
                // 持续松开状态，检查是否超时
                if (key->doubleClickTicks >= DOUBLE_CLICK_WINDOW_MS) 
                {
                    // 超时了，根据按下的次数触发对应事件
                    if (key->clickCount == 1) {
                        if (key->cbClick) key->cbClick(key->arg);
                    }
                    else if (key->clickCount == 2) {
                        if (key->cbDouble) key->cbDouble(key->arg);
                    }
                    else {
                        // 超过2次，通常也可以算作双击，或者忽略
                        if (key->cbDouble) key->cbDouble(key->arg);
                    }
                    
                    // 复位状态
                    key->state = KEY_STATE_IDLE;
                    key->clickCount = 0;
                }
            }
            break;

        // --- 状态: 长按后等待完全松开 ---
        case KEY_STATE_LONG_PRESS_HELD:
            if (!isActive) {
                key->state = KEY_STATE_IDLE;
                key->clickCount = 0;
            }
            break;

        default:
            key->state = KEY_STATE_IDLE;
            break;
    }
}