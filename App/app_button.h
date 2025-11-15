// app_button.h
#ifndef APP_BUTTON_H
#define APP_BUTTON_H

/**
 * @brief 按键应用层初始化 (你想要的那个 "按键初始化程序")
 * main() 应该在系统初始化后调用它一次。
 */
void Button_Init(void);

/**
 * @brief 按键应用层轮询 (在主循环中调用)
 * 负责处理 "慢速" 的应用逻辑 (APP_Handle...)
 */
void Button_Poll(void);

/**
 * @brief 按键应用层 Tick (在 SysTick 中断中调用)
 * 负责 "快速" 的扫描 (调用 gpio_key_scan_tick())
 */
void Button_Tick_Handler(void);

#endif