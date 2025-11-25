/**
 * @file    battery_drv.c
 * @brief   电池驱动管理模块 (非阻塞版)
 * @details
 * - 使用非阻塞方式读取 ADC 值。
 * - Bat_Poll() 函数需要被周期性调用以驱动内部状态机。
 * - 保留了“一阶滞后滤波”和“滞回区间比较”算法。
 * @author  Cline (AI Assistant)
 * @version 2.0
 * @date    2025-11-21
 */

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "gd32f30x.h"
#include "systick.h"
#include "delay.h"
#include "battery_drv.h"
#include "RTT_Debug.h"

// =========================================================
//  宏定义与参数配置
// =========================================================
#define ADC_MAX_VALUE       0xFFF   // 12位ADC测量最大值 (4095)
#define POSI_DIV_RESI       1       // 正极分压电阻 100K
#define NEGA_DIV_RESI       3       // 负极分压电阻 300K
#define ADC_VREF_VOLT       3300    // 参考电压 3.3V (mV)

// 电量等级滞回阈值 (单位: mV)
#define V_LEVEL_4_UP        3950
#define V_LEVEL_4_DOWN      3900
#define V_LEVEL_3_UP        3800
#define V_LEVEL_3_DOWN      3750
#define V_LEVEL_2_UP        3650
#define V_LEVEL_2_DOWN      3600
#define V_LEVEL_1_UP        3500
#define V_LEVEL_1_DOWN      3450

// 硬件引脚检测宏
#define USB_PLUGIN_DETECT       gpio_input_bit_get(GPIOC, GPIO_PIN_13)  // PC13: USB插入检测 (低电平插入)
#define BATTERY_CHARGE_DETECT   gpio_input_bit_get(GPIOC, GPIO_PIN_7)   // PC7: 充电状态检测 (低电平充电中)

// =========================================================
//  静态变量 (s_)
// =========================================================
static BatteryLevel_t s_batLevel = BATTERY_LEVEL_GRID_2;
static BatteryState_t s_batState = BATTERY_NOT_CHARGE;
static uint16_t       s_batVoltageMv = 3750; // 默认电压
static float          s_filteredVolt = 3750.0f; // 滤波算法的迭代变量

// =========================================================
//  静态 (Private) 函数声明
// =========================================================
static void _Bat_GpioInit(void);
static void _Bat_AdcInit(void);
static void _Bat_CalLevel(uint16_t volt);
static BatteryState_t _Bat_ReadState(void);

// =========================================================
//  全局 (Public) 函数实现
// =========================================================

void Bat_Init(void)
{
    _Bat_GpioInit();
    _Bat_AdcInit();
    
    // 延时等待ADC稳定
    Delay_Ms(5);
    
    // 主动发起第一次ADC转换
    adc_software_trigger_enable(ADC0, ADC_REGULAR_CHANNEL);
}

void Bat_Poll(void)
{
    // 1. 检查ADC转换是否完成 (非阻塞)
    if (adc_flag_get(ADC0, ADC_FLAG_EOC))
    {
        // 2. 读取ADC值 (硬件会自动清除 EOC 标志)
        uint16_t adcVal = adc_regular_data_read(ADC0);
        
        // 3. 将ADC值转换为物理电压 (mV)
        uint16_t rawVolt = (adcVal * ADC_VREF_VOLT * (POSI_DIV_RESI + NEGA_DIV_RESI)) / (ADC_MAX_VALUE * NEGA_DIV_RESI);

        // 4. 一阶滞后滤波 (Software Low Pass Filter)
        // Y(n) = α * X(n) + (1-α) * Y(n-1)
        s_filteredVolt = (5.0f * (float)rawVolt + 95.0f * s_filteredVolt) / 100.0f;
        s_batVoltageMv = (uint16_t)s_filteredVolt;
        
        // 5. 更新电池电量等级
        _Bat_CalLevel(s_batVoltageMv);
        
        // 6. 再次启动下一次ADC转换 (关键!)
        adc_software_trigger_enable(ADC0, ADC_REGULAR_CHANNEL);
    }
    
    // 7. 更新充电状态 (GPIO读取很快，每次轮询都读没问题)
    s_batState = _Bat_ReadState();
}

uint16_t Bat_GetVoltage_mV(void)
{
    return s_batVoltageMv;
}

BatteryState_t Bat_GetState(void)
{
    return s_batState;
}

BatteryLevel_t Bat_GetLevel(void)
{
    return s_batLevel;
}

void Bat_Test(void)
{
    DBG_log("Volt: %d mV, Level: %d, State: %d\r\n", s_batVoltageMv, s_batLevel, s_batState);
}


// =========================================================
//  静态 (Private) 函数实现
// =========================================================

static void _Bat_GpioInit(void)
{
    rcu_periph_clock_enable(RCU_GPIOC);
    gpio_init(GPIOC, GPIO_MODE_AIN, GPIO_OSPEED_10MHZ, GPIO_PIN_5);
    gpio_init(GPIOC, GPIO_MODE_IPU, GPIO_OSPEED_10MHZ, GPIO_PIN_7 | GPIO_PIN_13);
}

static void _Bat_AdcInit(void)
{
    rcu_periph_clock_enable(RCU_ADC0);
    rcu_adc_clock_config(RCU_CKADC_CKAPB2_DIV8);
    
    adc_mode_config(ADC_MODE_FREE);
    adc_special_function_config(ADC0, ADC_CONTINUOUS_MODE, DISABLE); // 关闭硬件自动连续模式
    adc_special_function_config(ADC0, ADC_SCAN_MODE, DISABLE);
    adc_data_alignment_config(ADC0, ADC_DATAALIGN_RIGHT);
    adc_channel_length_config(ADC0, ADC_REGULAR_CHANNEL, 1);
    
    adc_regular_channel_config(ADC0, 0, ADC_CHANNEL_15, ADC_SAMPLETIME_55POINT5);
    
    adc_external_trigger_source_config(ADC0, ADC_REGULAR_CHANNEL, ADC0_1_2_EXTTRIG_REGULAR_NONE);
    adc_external_trigger_config(ADC0, ADC_REGULAR_CHANNEL, ENABLE);
    
    adc_enable(ADC0);
    
    Delay_Ms(1); // 等待ADC上电稳定
    adc_calibration_enable(ADC0);
}

static BatteryState_t _Bat_ReadState(void)
{
    if (USB_PLUGIN_DETECT == 0 && BATTERY_CHARGE_DETECT == 0)
    {
        return BATTERY_IS_CHARGING;
    }
    else if (USB_PLUGIN_DETECT == 0 && BATTERY_CHARGE_DETECT == 1)
    {
        return BATTERY_CHARGE_FULL;
    }
    return BATTERY_NOT_CHARGE;
}

static void _Bat_CalLevel(uint16_t volt)
{
    uint16_t calVolt = volt;

    if (_Bat_ReadState() != BATTERY_NOT_CHARGE)
    {
        if(calVolt > 130) calVolt -= 130; 
    }

    switch (s_batLevel)
    {
        case BATTERY_LEVEL_GRID_4:
            if (calVolt < V_LEVEL_4_DOWN) s_batLevel = BATTERY_LEVEL_GRID_3;
            break;
        case BATTERY_LEVEL_GRID_3:
            if (calVolt >= V_LEVEL_4_UP)       s_batLevel = BATTERY_LEVEL_GRID_4;
            else if (calVolt < V_LEVEL_3_DOWN) s_batLevel = BATTERY_LEVEL_GRID_2;
            break;
        case BATTERY_LEVEL_GRID_2:
            if (calVolt >= V_LEVEL_3_UP)       s_batLevel = BATTERY_LEVEL_GRID_3;
            else if (calVolt < V_LEVEL_2_DOWN) s_batLevel = BATTERY_LEVEL_GRID_1;
            break;
        case BATTERY_LEVEL_GRID_1:
            if (calVolt >= V_LEVEL_2_UP)       s_batLevel = BATTERY_LEVEL_GRID_2;
            else if (calVolt < V_LEVEL_1_DOWN) s_batLevel = BATTERY_LEVEL_GRID_0;
            break;
        case BATTERY_LEVEL_GRID_0:
            if (calVolt >= V_LEVEL_1_UP)       s_batLevel = BATTERY_LEVEL_GRID_1;
            break;
        default:
            s_batLevel = BATTERY_LEVEL_GRID_2;
            break;
    }
}
