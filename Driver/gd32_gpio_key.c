// gpio_gpio_key_t.c
#include "gd32_gpio_key.h"
#include <stddef.h> // C的标准库，为了使用 NULL

// 1. 定义抖动时间
// 定义gpio_key_t_scan_tick() 是每 5ms 被调用一次
// 那么 20ms 的抖动时间就需要计数 4 次
#define DEBOUNCE_TICKS 4

//定义多击（例如双击）的超时窗口
// 两次点击（从第一次释放到第二次超时）的最大间隔
// 测试为 300ms
#define DOUBLE_CLICK_TIMEOUT 60 // 

// 2. 定义内部状态机的各个状态
// 这些状态对 main.c 是隐藏的
#define STATE_IDLE 0             // 状态0: 空闲 (按键松开)
#define STATE_DEBOUNCE_PRESS 1   // 状态1: 抖动中 (检测到按下，正在确认)
#define STATE_PRESSED 2          // 状态2: 已按下
#define STATE_DEBOUNCE_RELEASE 3 // 状态3: 抖动中 (检测到松开，正在确认)
#define STATE_WAIT_FOR_NEXT 4    // 状态4: 等待下一次点击 (用于处理多击) // 

/* ========================================================================= */
/* ================== 以下是提供给app_button的 "API" 实现 ================== */
/* ========================================================================= */
// 1. 实现init 函数
void gpio_key_init(gpio_key_t *gpio_key_t,
                   uint32_t gpio_periph,
                   uint32_t pin,
                   uint8_t active_level)
{
    if (gpio_key_t == NULL)
        return;

    // 存储 GPIO 信息
    gpio_key_t->gpio_periph = gpio_periph;
    gpio_key_t->pin = pin;
    gpio_key_t->active_level = active_level;

    // 状态和事件
    gpio_key_t->on_press = NULL;
    gpio_key_t->on_release = NULL;       // 
    gpio_key_t->on_double_click = NULL; // 
    gpio_key_t->user_data = NULL;
    gpio_key_t->_state = STATE_IDLE; 
    gpio_key_t->_debounce_counter = 0;
    gpio_key_t->_multi_click_counter = 0; // 
    gpio_key_t->_click_count = 0;         // 
}

// 注册按下事件回调
void gpio_key_register_on_press(gpio_key_t *gpio_key_t, gpio_key_event_callback_t cb, void *user_data)
{
    gpio_key_t->on_press = cb;
    gpio_key_t->user_data = user_data;
}

// 注册释放事件回调 // 
void gpio_key_register_on_release(gpio_key_t *gpio_key_t, gpio_key_event_callback_t cb, void *user_data)
{
    gpio_key_t->on_release = cb;
    gpio_key_t->user_data = user_data;
}

// 注册双击事件回调 // 
void gpio_key_register_on_double_click(gpio_key_t *gpio_key_t, gpio_key_event_callback_t cb, void *user_data)
{
    gpio_key_t->on_double_click = cb;
    gpio_key_t->user_data = user_data;
}


// 3. 实现按键扫描(scan_tick)函数
void gpio_key_scan_tick(gpio_key_t *gpio_key_t)
{
    if (gpio_key_t == NULL)
        return;

    // --- 第 1 步：读取电平 ---
    uint8_t pin_level = gpio_input_bit_get(gpio_key_t->gpio_periph, gpio_key_t->pin);

    // --- 第 2 步：运行状态机 ---

    switch (gpio_key_t->_state)
    {
    case STATE_IDLE: // 状态0: 空闲
    {
        // 确保计数器清零
        gpio_key_t->_click_count = 0; // <-- 修改

        // 检查：读取到的电平是否等于“激活电平”？
        if (pin_level == gpio_key_t->active_level)
        {
            // 是的，检测到按下信号
            // 切换到“按下抖动”状态
            gpio_key_t->_state = STATE_DEBOUNCE_PRESS;
            // 重置抖动计数器
            gpio_key_t->_debounce_counter = 0;
        }
        break; // 结束当前状态的处理
    }

    case STATE_DEBOUNCE_PRESS: // 状态1: 按下抖动中
    {
        // 检查：电平是否还保持在“激活电平”？
        if (pin_level == gpio_key_t->active_level)
        {
            // 是的，继续计数
            gpio_key_t->_debounce_counter++;

            // 检查：计数器是否达到抖动阈值？
            if (gpio_key_t->_debounce_counter >= DEBOUNCE_TICKS)
            {
                // 是的，抖动结束，确认按下
                // 切换到“已按下”状态
                gpio_key_t->_state = STATE_PRESSED;

                // !!! 关键：触发“按下”事件 !!!
                if (gpio_key_t->on_press != NULL)
                {
                    gpio_key_t->on_press(gpio_key_t->user_data);
                }
            }
        }
        else
        {
            // 否，电平跳回去了（说明是干扰信号）
            // 回到“空闲”状态
            gpio_key_t->_state = STATE_IDLE;
        }
        break;
    }

    case STATE_PRESSED: // 状态2: 已按下
    {
        // 检查：电平是否不再是“激活电平”？（即松开了）
        if (pin_level != gpio_key_t->active_level)
        {
            // 是的，检测到松开信号
            // 切换到“松开抖动”状态
            gpio_key_t->_state = STATE_DEBOUNCE_RELEASE;
            // 重置抖动计数器
            gpio_key_t->_debounce_counter = 0;
        }
        break;
    }

    case STATE_DEBOUNCE_RELEASE: // 状态3: 松开抖动中
    {
        // 检查：电平是否还保持在“非激活电平”？
        if (pin_level != gpio_key_t->active_level)
        {
            // 是的，继续计数
            gpio_key_t->_debounce_counter++;

            // 检查：计数器是否达到抖动阈值？
            if (gpio_key_t->_debounce_counter >= DEBOUNCE_TICKS)
            {
                // 是的，抖动结束，确认松开

                // !!! 关键：触发“释放”事件 !!! // <-- 修改
                if (gpio_key_t->on_release != NULL)
                {
                    gpio_key_t->on_release(gpio_key_t->user_data);
                }

                // 进入等待状态，以检测多击
                gpio_key_t->_state = STATE_WAIT_FOR_NEXT; // <-- 修改
                gpio_key_t->_multi_click_counter = 0;    // <-- 新增
                gpio_key_t->_click_count++;               // <-- 新增
            }
        }
        else
        {
            // 否，电平又跳回去了（按键被再次按下）
            // 回到“已按下”状态
            gpio_key_t->_state = STATE_PRESSED;
        }
        break;
    }

    // <-- 以下为双击状态-->
    case STATE_WAIT_FOR_NEXT: // 状态4: 等待下一次点击
    {
        // 检查：是否又被按下了？
        if (pin_level == gpio_key_t->active_level)
        {
            // 是的，在超时前按下了
            // 这启动了下一次点击（例如双击中的第二次点击）
            gpio_key_t->_state = STATE_DEBOUNCE_PRESS;
            gpio_key_t->_debounce_counter = 0;
        }
        else
        {
            // 否，保持松开状态，多击计时器运行
            gpio_key_t->_multi_click_counter++;

            // 检查：是否达到了多击超时？
            if (gpio_key_t->_multi_click_counter >= DOUBLE_CLICK_TIMEOUT)
            {
                // 是的，超时了。点击序列结束
                
                // 检查：刚才的点击次数是多少？
                if (gpio_key_t->_click_count == 2)
                {
                    // !!! 关键：触发“双击”事件 !!!
                    if (gpio_key_t->on_double_click != NULL)
                    {
                        gpio_key_t->on_double_click(gpio_key_t->user_data);
                    }
                }
                // (这里可以
                // else if (gpio_key_t->_click_count == 1) {
                //    触发单击事件...
                // }
                // )

                // 无论如何，重置状态，返回空闲
                gpio_key_t->_state = STATE_IDLE;
                gpio_key_t->_click_count = 0;
            }
        }
        break;
    }
    }
}