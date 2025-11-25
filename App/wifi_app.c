/**
 *******************************************************************************
 * @file    wifi_app.c
 * @brief   L3 - 顶层 WiFi 应用 (Application) 的实现
 * @author  (你的名字)
 * @date    2025-11-18
 *
 * @brief
 * 实现了 L3 顶层应用层的业务逻辑状态机。
 * * * 核心: WifiNetworkTask()
 * 这是你的顶层状态机，负责编排 L2 提供的 API，
 * 以完成“初始化”->“连接热点”->“连接服务器”->“循环通信”
 * 这一完整的业务流程。
 * * * 依赖:
 * - L2 (wifi_at_driver.h): 调用 WifiAt_...() 系列函数。
 *******************************************************************************
 */

#include "wifi_app.h"
#include "wifi_at_driver.h" // 依赖 L2 的“积木”
#include "RTT_Debug.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <stdbool.h>



/**
 * @brief L3 的“顶层工作状态” (你的原始 WifiWorkState_t)
 * * 这定义了“我们现在在干什么”的顶层业务状态：
 * - INIT_WIFI_MODULE:      正在“初始化模块”
 * - CONNECT_WIFI_HOTSPOT:  正在“连接热点”
 * - CONNECT_IOT_SERVER:    正在“连接服务器”
 * - COMM_IOT_SERVER:       已连接，正在“循环通信”
 * - HWRESET_WIFI_MODULE:   出错，需要硬件复位
 */
typedef enum
{
	INIT_WIFI_MODULE,
	CONNECT_WIFI_HOTSPOT,
	CONNECT_IOT_SERVER,
	COMM_IOT_SERVER,
	HWRESET_WIFI_MODULE,
	WIFI_MODULE_ERROR,
} WifiWorkState_t;


/**
 *******************************************************************************
 * @brief (L3) 你的顶层状态机 WifiNetworkTask
 * @brief 它的逻辑被完全保留，但现在它变得非常干净：
 * @brief 它只调用 L2 提供的清晰的 API (WifiAt_InitModule, ...)
 *******************************************************************************
 */
void WifiNetworkTask(void)
{
	WifiCommState_t commState; // 这是 L2 返回的“积木”状态
	static WifiWorkState_t s_workState = INIT_WIFI_MODULE; // L3 自己的“顶层”状态
	
	switch (s_workState)
	{
		/* * L3 状态：初始化模块
		 * 职责：调用 L2 的“初始化”积木，并等待 L2 返回 OK
		 */
		case INIT_WIFI_MODULE:
            /* 关键修改：调用 L2 API */
			commState = WifiAt_InitModule();
			
			if (commState == WIFI_COMM_OK) // L2 报告“完成”
			{
				s_workState = CONNECT_WIFI_HOTSPOT; // L3 进入下一个状态
			}
			if (commState == WIFI_COMM_FAIL) // L2 报告“失败”
			{
				s_workState = HWRESET_WIFI_MODULE; // L3 进入错误处理状态
			}
            /* 如果是 WAIT，则 break，下次循环继续调用 WifiAt_InitModule() */
			break; 
            
		/* * L3 状态：连接热点
		 * 职责：调用 L2 的“连接热点”积木，并等待 L2 返回 OK
		 */
		case CONNECT_WIFI_HOTSPOT:
			commState = WifiAt_ConnectHotspot();
            
			if (commState == WIFI_COMM_OK) 
			{
				s_workState = CONNECT_IOT_SERVER; // L3 进入下一个状态
			}
			else if (commState == WIFI_COMM_FAIL) 
			{
				s_workState = INIT_WIFI_MODULE; // 失败了，回到上一步
			}
			break;
            
		/* * L3 状态：连接服务器
		 * 职责：调用 L2 的“连接服务器”积木，并等待 L2 返回 OK
		 */
		case CONNECT_IOT_SERVER:
			commState = WifiAt_ConnectServer();
            
			if (commState == WIFI_COMM_OK) 
			{
				s_workState = COMM_IOT_SERVER; // 成功，进入“通信”状态
			}
			else if (commState == WIFI_COMM_FAIL) 
			{
				s_workState = INIT_WIFI_MODULE; // 失败了，回到第一步
			}
			break;
            
		/* * L3 状态：正常通信
		 * 职责：调用 L2 的“通信”积木，L2 将在内部处理收发
		 */
		case COMM_IOT_SERVER:
		//	commState = WifiAt_CommServer();
		{
           static bool s_isPrinted = false;
            if (!s_isPrinted) 
			
			{
                DBG_log("=== TEST SUCCESS: WiFi & MQTT Connected! Now Idle... ===\n");
                s_isPrinted = true; 
            }    
			if (commState == WIFI_COMM_OK) 
			{
				s_workState = COMM_IOT_SERVER; // 保持在此状态
			}
			else if (commState == WIFI_COMM_FAIL) // 通信失败了
			{
				s_workState = INIT_WIFI_MODULE; // 可能是掉线了，回到第一步
			}
		}
			break;
            
        /* * L3 状态：硬件复位 (错误处理)
		 */
		case HWRESET_WIFI_MODULE:
            /* * TODO: 在 L2 (wifi_at_driver) 中提供一个
             * WifiAt_HwReset() 函数，该函数内部调用 L1 的
             * WifiModuleDisable() 和 WifiModuleEnable()。
             * 这样 L3 就不需要知道 L1 的存在。
             */
             /* WifiAt_HwReset(); */
            s_workState = INIT_WIFI_MODULE; // 复位后，回到第一步
			break;
            
		case WIFI_MODULE_ERROR:
			// 严重的错误状态
			break;
            
		default:
			break;	
	}
}