/**
 *******************************************************************************
 * @file    wifi_drv.c
 * @brief   L1 - ESP32-C2 WiFi模块 硬件驱动的实现
 * @author  (你的名字)
 * @date    2025-11-18
 *
 * @brief
 * 实现了 L1 硬件驱动层的具体功能。
 * * 已根据你的注释，将硬件从 USART2 (PB10/PB11) 
 * * 更新为 USART1 (PA2/PA3)，EN 引脚更新为 PA7。
 * * DMA 通道也相应地从 DMA_CH2 更新为 DMA_CH3 (用于USART1_RX)。
 *
 *******************************************************************************
 */

#include <stdint.h>
#include <stdbool.h>
#include "RTT_Debug.h"
#include <string.h>
#include "gd32f30x.h"
#include "wifi_drv.h"
#include "delay.h" 
#include "lwrb.h"  // 引入 LwRB 库

/* LwRB 实例和其物理内存 */
static lwrb_t rx_ringbuffer;
static uint8_t rx_buffer_data[WIFI_DRV_RX_BUFFER_SIZE];

/* DMA 接收缓冲区 (硬件层) */
static uint8_t g_dmaRcvBuf[WIFI_MAX_BUF_SIZE];

/**
 *******************************************************************************
 * @brief (L1-私有) 初始化 GPIO
 * @brief 配置 PA2(TX), PA3(RX), PA7(EN) 的时钟和模式。
 * @param None
 * @return None
 *******************************************************************************
 */
static void GpioInit(void)
{
	rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_AF); // 使能 AFIO 时钟

    /* USART1_TX (PA2) -> AF_PP (复用推挽输出) */
	gpio_init(GPIOA, GPIO_MODE_AF_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_2);
    
    /* USART1_RX (PA3) -> IPU (上拉输入) */
	gpio_init(GPIOA, GPIO_MODE_IPU, GPIO_OSPEED_50MHZ, GPIO_PIN_3); 

    /* WIFI_EN (PA7) -> OUT_PP (通用推挽输出) */
	gpio_init(GPIOA, GPIO_MODE_OUT_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_7);
}

/**
 *******************************************************************************
 * @brief (L1) 使能 WiFi 模块
 * @brief PA7 置高
 *******************************************************************************
 */
void WifiModuleEnable(void)
{
	DBG_log("wifi module, enabling...\n");
	gpio_bit_set(GPIOA, GPIO_PIN_7);   // 使能WIFI模组
}

/**
 *******************************************************************************
 * @brief (L1) 禁能 WiFi 模块
 * @brief PA7 置低
 *******************************************************************************
 */
void WifiModuleDisable(void)
{
	DBG_log("wifi module, disabling...\n");
	gpio_bit_reset(GPIOA, GPIO_PIN_7); // 禁能WIFI模组
}

/**
 *******************************************************************************
 * @brief (L1-私有) 初始化 USART1
 * @brief 配置 USART1 为 115200 波特率, 8N1 模式, 
 * @brief 使能接收空闲(IDLE)中断和 DMA 接收。
 * @param baudRate: 波特率
 * @return None
 *******************************************************************************
 */
static void UartInit(uint32_t baudRate)
{
	/* 使能 USART1 时钟 (APB2) */
	rcu_periph_clock_enable(RCU_USART1);
	
	/* 复位 USART1 */
	usart_deinit(USART1);
	
	/* 8-N-1 默认配置 */
	
	/* 设置波特率 */ 
	usart_baudrate_set(USART1, baudRate);
	/* 使能发送 */
	usart_transmit_config(USART1, USART_TRANSMIT_ENABLE);
	/* 使能接收 */
	usart_receive_config(USART1, USART_RECEIVE_ENABLE);
	/* 打开空闲(IDLE)中断 */
	usart_interrupt_enable(USART1, USART_INT_IDLE);
	/* 使能串口dma接收 */
	usart_dma_receive_config(USART1, USART_RECEIVE_DMA_ENABLE);
	/* 使能NVIC中断 */
	nvic_irq_enable(USART1_IRQn, 0, 0); // 注意是 USART1_IRQn
	/* 使能 UART */
	usart_enable(USART1);
}

/* USART1 的数据寄存器地址 */
#define USART1_DATA_ADDR  (USART1 + 0x04)

/**
 *******************************************************************************
 * @brief (L1-私有) 初始化 DMA
 * @brief 配置 DMA0_CH3 用于 USART1_RX -> 内存
 * @param None
 * @return None
 *******************************************************************************
 */
static void DmaInit(void)
{
	/* 使能DMA时钟 */
	rcu_periph_clock_enable(RCU_DMA0);
	/* 复位DMA通道 (USART1_RX 对应 DMA0_CH3) */
	dma_deinit(DMA0, DMA_CH3);
	
	dma_parameter_struct dmaStruct;
	dma_struct_para_init(&dmaStruct);
	/* 方向: 外设 -> 内存 */ 
	dmaStruct.direction = DMA_PERIPHERAL_TO_MEMORY;
	/* 源地址: USART1 数据寄存器 */ 
	dmaStruct.periph_addr = USART1_DATA_ADDR;
	/* 源地址固定 */ 
	dmaStruct.periph_inc = DMA_PERIPH_INCREASE_DISABLE;
	/* 源数据位宽: 8-bit */ 
	dmaStruct.periph_width = DMA_PERIPHERAL_WIDTH_8BIT;
	
	/* 目的地址: DMA中转缓冲区 */
	dmaStruct.memory_addr = (uint32_t)g_dmaRcvBuf;
	/* 目的地址增长 */ 
	dmaStruct.memory_inc = DMA_MEMORY_INCREASE_ENABLE;
	/* 目的数据位宽: 8-bit */ 
	dmaStruct.memory_width = DMA_MEMORY_WIDTH_8BIT;
	/* 传输次数: 缓冲区大小 */ 
	dmaStruct.number = WIFI_MAX_BUF_SIZE;
	/* 优先级: 高 */ 
	dmaStruct.priority = DMA_PRIORITY_HIGH;
	
    /* 初始化 DMA0_CH3 */
	dma_init(DMA0, DMA_CH5, &dmaStruct);
	/* 使能 DMA0_CH3 */ 
	dma_channel_enable(DMA0, DMA_CH5);
}

/**
 *******************************************************************************
 * @brief (L1) 驱动总初始化
 *******************************************************************************
 */
void WifiDrvInit(void)
{
	GpioInit();
	UartInit(115200);
	DmaInit();
	
    /* 初始化 LwRB 环形缓冲区 */
    lwrb_init(&rx_ringbuffer, rx_buffer_data, sizeof(rx_buffer_data));
    
	WifiModuleEnable(); // 默认使能模块
}

/**
 *******************************************************************************
 * @brief L1 核心 - USART1 中断服务程序
 * @brief 职责: 数据的“生产者” (Producer)
 * @brief 1. 当 UART 空闲 (一条消息接收完毕) 时触发。
 * @brief 2. 计算 DMA 刚刚搬运了多少数据。
 * @brief 3. 把这些数据“扔进” LwRB 环形缓冲区。
 * @brief 4. 重置 DMA，准备下一次接收。
 *******************************************************************************
 */
void USART1_IRQHandler(void) // 注意: 对应 USART1
{
	if (usart_interrupt_flag_get(USART1, USART_INT_FLAG_IDLE) != RESET) 
	{
		usart_data_receive(USART1); // 清除IDLE标志
		
        // 1. 计算本次DMA收到了多少数据
		uint16_t pktLen = WIFI_MAX_BUF_SIZE - dma_transfer_number_get(DMA0, DMA_CH3);
		
        if (pktLen > 0)
        {
            /* 2. 关键：将数据安全地写入 LwRB */
            lwrb_write(&rx_ringbuffer, g_dmaRcvBuf, pktLen);
        }
        
        // 3. 重置DMA
		dma_channel_disable(DMA0, DMA_CH5);
		dma_transfer_number_config(DMA0, DMA_CH5, WIFI_MAX_BUF_SIZE);
		dma_channel_enable(DMA0, DMA_CH5);
	}
}

/**
 *******************************************************************************
 * @brief (L1) LwRB 数据读取 (非阻塞)
 * @brief L2 (AT驱动层) 在主循环中调用这个函数来“消费”数据。
 *******************************************************************************
 */
uint16_t WifiDrv_Read(uint8_t *buffer, uint16_t max_len)
{
    // 从 LwRB 安全地读取数据
    return lwrb_read(&rx_ringbuffer, buffer, max_len);
}

/**
 *******************************************************************************
 * @brief (L1) 阻塞式发送
 *******************************************************************************
 */
void WifiDrv_SendString(char *sendStr)
{
	DBG_log("wifi send cmd:%s\n", sendStr);
	while (*sendStr != '\0')
	{
		usart_data_transmit(USART1, *sendStr); 
		while (usart_flag_get(USART1, USART_FLAG_TBE) == RESET); 
		sendStr++;
	}
}