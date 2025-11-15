#include <stdint.h>
#include "gd32f30x.h"
#include "led_driver.h"

typedef struct
{
	rcu_periph_enum rcu;
	uint32_t gpio;
	uint32_t pin;
} LedGpio_t;

static LedGpio_t g_gpioList[] = 
{
	{RCU_GPIOA, GPIOA, GPIO_PIN_1},
	
};

#define LED_NUM_MAX  (sizeof(g_gpioList) / sizeof(g_gpioList[0])) // sizeof(LedGpio_t)
/**
***********************************************************
* @brief LED硬件初始化
* @param
* @return 
***********************************************************
*/
void LedDrvInit(void)
{
	/*************GPIO初始化************/
	for (uint8_t i = 0; i < LED_NUM_MAX; i++)
	{
		rcu_periph_clock_enable(g_gpioList[i].rcu);
		gpio_init(g_gpioList[i].gpio, GPIO_MODE_OUT_PP, GPIO_OSPEED_50MHZ, g_gpioList[i].pin);
	}
}

/**
***********************************************************
* @brief 点亮LED
* @param ledNo，LED标号，0~2
* @return 
***********************************************************
*/
void TurnOnLed(uint8_t ledNo)
{
	gpio_bit_write(g_gpioList[ledNo].gpio, g_gpioList[ledNo].pin, SET);
}

/**
***********************************************************
* @brief 熄灭LED
* @param ledNo，LED标号，0~2
* @return 
***********************************************************
*/
void TurnOffLed(uint8_t ledNo)
{
	gpio_bit_write(g_gpioList[ledNo].gpio, g_gpioList[ledNo].pin, RESET);
}

/**
***********************************************************
* @brief LED状态取反
* @param ledNo，LED标号，0~2
* @return 
***********************************************************
*/
void ToggleLed(uint8_t ledNo)
{
	FlagStatus status = gpio_input_bit_get(g_gpioList[ledNo].gpio, g_gpioList[ledNo].pin);
	gpio_bit_write(g_gpioList[ledNo].gpio, g_gpioList[ledNo].pin, (bit_status)(1 - status));
}
