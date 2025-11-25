/**
 * @file      task_key.c
 * @author    Brav
 * @brief     Key task implementation for PC4.
 * @version   1.1
 * @date      2025-11-24
 */

#include "task_key.h"
#include "key_drv.h"
#include "sys_data.h"
#include "gd32f30x.h" 
#include <stdbool.h>

/*==================================================================================================
* PRIVATE VARIABLES
==================================================================================================*/

/** @brief 按键对象实例 */
static Key_t s_key1;

/*==================================================================================================
* PRIVATE CALLBACK FUNCTIONS
==================================================================================================*/

static void OnKey_Click(void *arg)
{
    (void)arg;
    SysData_Set_KeyEvent(KEY_ID_1, KEY_EVT_CLICK);
    // 可以在这里加一个 LED 翻转来测试，例如: ToggleLed(LED1);
}

static void OnKey_Double(void *arg)
{
    (void)arg;
    SysData_Set_KeyEvent(KEY_ID_1, KEY_EVT_DOUBLE);
}

static void OnKey_Long(void *arg)
{
    (void)arg;
    SysData_Set_KeyEvent(KEY_ID_1, KEY_EVT_LONG_PRESS);
}

/*==================================================================================================
* PUBLIC FUNCTION IMPLEMENTATIONS
==================================================================================================*/

/**
 * @brief  按键任务初始化
 * @note   在 main.c 的 Scheduler_Init() 之前调用
 */
void Task_Key_Init(void)
{
    // [重要] 1. 开启 GPIOC 时钟 (原代码是 GPIOA)
    rcu_periph_clock_enable(RCU_GPIOC);

    // [重要] 2. 配置 PC4 为浮空输入
    // 假设你的按键电路有外部上拉，则用浮空；如果没有，用 GPIO_MODE_IPU (上拉输入)
    // 这里默认使用 IPU (上拉输入)，这样更稳健，不需要外部电阻
    gpio_init(GPIOC, GPIO_MODE_IPU, GPIO_OSPEED_50MHZ, GPIO_PIN_4);
    
    // 3. 初始化驱动对象
    // Port: GPIOC, Pin: GPIO_PIN_4
    // ActiveLevel: 0 (低电平有效，即按下接地)
    Key_Init(&s_key1, GPIOC, GPIO_PIN_4, 0);

    // 4. 注册回调
    Key_Register_Callbacks(&s_key1, OnKey_Click, OnKey_Double, OnKey_Long);
}

/**
 * @brief  按键扫描任务
 * @note   由调度器每 20ms 调用一次
 */
void Task_Key_Scan(void *arg)
{
    (void)arg; 
    
    // 执行扫描，传入周期 20ms
    Key_Scan(&s_key1, 20);
}