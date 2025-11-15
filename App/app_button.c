// app_button.c
#include <stdio.h>
#include <stddef.h>
#include "app_button.h"
#include "led_driver.h"
#include "gd32_gpio_key.h"       // 1. "APP层" 包含了 "DRIVER层"
// --- 1. 定义我们项目中的所有按键实例 ---
// static 使它们成为本文件私有的
static gpio_key_t g_key1;
// (如果有10个按键, 就在这里定义 g_key3, g_key4...)

// --- 2. 定义所有事件标志 (私有) ---
static volatile uint8_t g_event_key1_pressed = 0;
// (g_event_key2_pressed, g_event_key3_pressed...)

// --- 3. 定义 "快速" ISR 回调 (私有) ---
static void ISR_Callback_Key1_Pressed(void* user_data) 
{
    g_event_key1_pressed = 1;
}

// --- 4. 定#include <stddef.h>义 "慢速" APP 逻辑 (私有) ---
static void APP_Handle_Key1_Press(void) 
{
    TurnOnLed(LED1);
    // 例如: send_can_message(0x101, ...);
}

/* ========================================================================= */
/* ================== 以下是提供给main函数的 "API" 实现 ================== */
/* ========================================================================= */

/**
 * @brief (APP层 API) 按键初始化程序
 */
void Button_Init(void) 
{
    /* 1. 使能按键的GPIO时钟 */
    rcu_periph_clock_enable(RCU_GPIOA);

    /* 2. 初始化按键的GPIO管脚为浮空输入 */
    gpio_init(GPIOA, GPIO_MODE_IN_FLOATING, GPIO_OSPEED_50MHZ, GPIO_PIN_0);

    // --- 在这里配置所有的按键 ---   
    // Key 1
    gpio_key_init(&g_key1, 
                  GPIOA, 
                  GPIO_PIN_0, 
                  0); // 0 = 低电平有效
    gpio_key_register_on_press(&g_key1, 
                               ISR_Callback_Key1_Pressed, 
                               NULL);
}

/**
 * @brief (APP层 API) 主循环轮询
 */
void Button_Poll(void) 
{
    // --- 在这里处理所有 "慢速" 事件 ---
    
    if (g_event_key1_pressed) 
    {
        g_event_key1_pressed = 0; // 清除标志
        APP_Handle_Key1_Press();  // 执行逻辑
    }
    
    // if (g_event_key2_pressed) { ... }
}

/**
 * @brief (APP层 API) SysTick 中断处理
 */
void Button_Tick_Handler(void) 
{
    // --- 在这里扫描所有按键 ---
    gpio_key_scan_tick(&g_key1);
    // (gpio_key_scan_tick(&g_key2)...)
}