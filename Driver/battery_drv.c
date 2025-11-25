/**
 * @file battery_drv.c
 * @brief 在這裡填寫文件簡要說明
 * 
 * 在這裡填寫更詳細的說明，可以使用 Markdown。
 * - 例如：實現了 XX 功能
 * - 依賴於 YY 模塊
 * 
 * @note 在這裡填寫注意事項
 * @author 您的名字 (you@email.com)
 * @version 1.0
 * @date 2025-11-CURRENT_DAY
 */

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "gd32f30x.h"
#include "delay.h"
#include "battery_drv.h"
#include "RTT_Debug.h"


// =========================================================
//  静态 (Private) 函数实现
// =========================================================
/**
 * @brief 初始化电池的充电和电压检测IO
 * @note  PC5引脚作为ADC通道15，设置为模拟输入，采集电池电压
 *        PC13与BJT的E极相连当接入外部电源时下拉至低电平，所以设置为内部上拉输入(此上来为内部弱上拉) 
 * @return void 
 */
static void GpioInit(void)
{
	rcu_periph_clock_enable(RCU_GPIOC);
	gpio_init(GPIOC, GPIO_MODE_AIN, GPIO_OSPEED_10MHZ, GPIO_PIN_5);
	gpio_init(GPIOC, GPIO_MODE_IPU, GPIO_OSPEED_10MHZ, GPIO_PIN_7 | GPIO_PIN_13);
}

/**
 * @brief 初始化电池电压检测ADC0的通道15
 * 当前项目ADC只用于采集电源电压
 * @return void 返回值說明
 */
static void AdcInit(void)
{
	/* 使能时钟；*/
	rcu_periph_clock_enable(RCU_ADC0);
	/* 设置分频系数；*/
	rcu_adc_clock_config(RCU_CKADC_CKAPB2_DIV6);  // 6分频，120MHz / 6 = 20MHz
	/* 设置独立模式；*/
	adc_mode_config(ADC_MODE_FREE);
	/* 设置连续模式；*/ 
	adc_special_function_config(ADC0, ADC_CONTINUOUS_MODE, ENABLE);
	/* 设置数据对齐；*/
	adc_data_alignment_config(ADC0, ADC_DATAALIGN_RIGHT);
	/* 设置转换通道个数；*/ 
	adc_channel_length_config(ADC0, ADC_REGULAR_CHANNEL, 1);
	/* 设置转换哪一个通道以及所处序列位置；*/ 
	adc_regular_channel_config(ADC0, 0, ADC_CHANNEL_15, ADC_SAMPLETIME_55POINT5);  // PC5对应通道15，放在序列寄存器的0序列中，55.5个周期
	/* 设置选择哪一个外部触发源；*/ 
	adc_external_trigger_source_config(ADC0, ADC_REGULAR_CHANNEL, ADC0_1_2_EXTTRIG_REGULAR_NONE);
	/* 使能外部触发；*/ 
	adc_external_trigger_config(ADC0, ADC_REGULAR_CHANNEL, ENABLE);
	/* 使能硬件滤波；*/ 
	adc_oversample_mode_config(ADC0, ADC_OVERSAMPLING_ALL_CONVERT, ADC_OVERSAMPLING_SHIFT_4B, ADC_OVERSAMPLING_RATIO_MUL16);
	adc_oversample_mode_enable(ADC0);
	/* 使能ADC；*/ 
	adc_enable(ADC0);
	/* 内部校准；*/ 
	DelayNus(50);
	adc_calibration_enable(ADC0);
	adc_software_trigger_enable(ADC0, ADC_REGULAR_CHANNEL);
}

/**
 * @brief 获取ADC转换数据
 * 
 * 获取ADC转换数据提供给电源电压计算函数(GetBatteryVolt)调用
 * @return  ADC0的数据寄存器数据(uint16_t)，该数据需转换为实际电压
 */
static uint16_t GetAdcVal(void)
{
    /* 等待转换完成标志 */
    while(!adc_flag_get(ADC0, ADC_FLAG_EOC));

    /* 读取数据寄存器 */
    return (adc_regular_data_read(ADC0));
}

/**
***********************************************************
* @brief ADC硬件初始化
* @param
* @return 
***********************************************************
*/
void BatteryDrvInit(void)
{
	GpioInit();
	AdcInit();
}


/*
	电池电压计算公式：(ADC测量值 / 0xFFF * 3300) * (4 / 3) 
*/

#define  ADC_MAX_VALUE  0xFFF // 12位ADC测量最大值
#define  POSI_DIV_RESI  1     // 对应正极分压电阻100K电阻
#define  NEGA_DIV_RESI  3     // 对应负极分压电阻300K电阻
#define  ADC_VREF_VOLT  3300  // 对应3.3v参考电压，转换成整数

/**
 * @brief 获取电池电压
 * @note 将ADC0的通道15数据转换成电池电压
 *       电池电压计算为减少浮点计算精度丢失，转换为整形运算
 * @return 电池电压
 */
uint16_t GetBatteryVolt(void)
{
	uint16_t volt;
	volt = (GetAdcVal() * ADC_VREF_VOLT * (POSI_DIV_RESI + NEGA_DIV_RESI)) / (ADC_MAX_VALUE * NEGA_DIV_RESI);
	return volt;
}


#define  USB_PLUGIN_DETECT       gpio_input_bit_get(GPIOC, GPIO_PIN_13)  // PC13用于检测是否插入USB线，高电平没有插入
#define  BATTERY_CHARGE_DETECT   gpio_input_bit_get(GPIOC, GPIO_PIN_7)   // PC7用于检测是否在充电，高电平没有充电或者已经充满，低电平正在充电

/**
 * @brief 在這裡填寫函數簡要說明
 * 
 * 在這裡填寫更詳細的說明。
 * 
 * @param param_name 參數說明
 * @return void 返回值說明
 */
BatteryState_t GetBatteryState(void)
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



static BatteryLevel_t  g_batteryLevel = OTHERLEVEL;//电池充电等级


static void CalBatteryLevel(uint16_t volt)
{
	if (GetBatteryState() == BATTERY_NOT_CHARGE)
	{
		/* 
		  电池电压有波动，但显示的电量格数不能回升。即未充电时，格数只能下降，不能上升
		*/
		if (volt >= 3900)
		{
			if (g_batteryLevel != BATTERY_LEVEL_GRID_3)
			{
				g_batteryLevel = BATTERY_LEVEL_GRID_4;
			}
		}	
		else if (volt >= 3750)
		{
			if (g_batteryLevel != BATTERY_LEVEL_GRID_2)
			{
				g_batteryLevel = BATTERY_LEVEL_GRID_3;
			}
		}		
		else if (volt >= 3600)
		{
			if (g_batteryLevel != BATTERY_LEVEL_GRID_1)
			{
				g_batteryLevel = BATTERY_LEVEL_GRID_2;
			}
		}		
		else if (volt >= 3450)
		{
			if (g_batteryLevel != BATTERY_LEVEL_GRID_0)
			{
				g_batteryLevel = BATTERY_LEVEL_GRID_1;
			}
		}
		else
		{
			g_batteryLevel = BATTERY_LEVEL_GRID_0;
		}
	}
	else
	{
		volt -= 130;  // 充电时，电压会高大约0.13V
		/* 
		  电池电压有波动，电压也会回落，但格数不能降。即：充电格数只能上升，不能下降
		*/

		if (volt >= 3900)
		{
			g_batteryLevel = BATTERY_LEVEL_GRID_4;
		}	
		else if (volt >= 3750)
		{
			if (g_batteryLevel != BATTERY_LEVEL_GRID_4)
			{
				g_batteryLevel = BATTERY_LEVEL_GRID_3;
			}
		}		
		else if (volt >= 3600)
		{
			if (g_batteryLevel != BATTERY_LEVEL_GRID_3)
			{
				g_batteryLevel = BATTERY_LEVEL_GRID_2;
			}
		}		
		else if (volt >= 3450)
		{
			if (g_batteryLevel != BATTERY_LEVEL_GRID_2)
			{
				g_batteryLevel = BATTERY_LEVEL_GRID_1;
			}
		}
		else
		{
			g_batteryLevel = BATTERY_LEVEL_GRID_0;
		}	
	}
}


BatteryLevel_t GetBatteryLevel(void)
{
	return g_batteryLevel;
}

void BatteryDrvProc(void)
{
	uint16_t volt;
	volt = GetBatteryVolt();
	CalBatteryLevel(volt);
}

void BatteryDrvTest(void)
{
	BatteryState_t batteryState;
	BatteryLevel_t batteryLevel;
	uint16_t batteryVolt;
	
	batteryVolt = GetBatteryVolt();
	batteryState = GetBatteryState();
	batteryLevel = GetBatteryLevel();
	DBG_log("batteryVolt = %d, batteryLevel = %d, batteryState = %d\n", batteryVolt, batteryLevel, batteryState);
}

