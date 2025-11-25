/**
 *******************************************************************************
 * @file    wifi_at_driver.h
 * @brief   L2 - AT 指令驱动层 (AT Command Driver) 的头文件
 * @author  (你的名字)
 * @date    2025-11-18
 *
 * @brief
 * 声明 L2 AT 指令驱动层的公共接口函数和类型定义。
 * 这一层是“协议翻译层”。
 * 它依赖 L1 驱动 (L1-HAL)，负责将 L3 (应用层) 的“意图”
 * 翻译成具体的 AT 指令状态机，并解析响应。
 * 它对 L3 的顶层业务逻辑 (先连Wi-Fi再连MQTT) 一无所知。
 *******************************************************************************
 */

#ifndef _WIFI_AT_DRIVER_H_
#define _WIFI_AT_DRIVER_H_
#include <stdint.h>
#include <stdbool.h>

/**
 * @brief L2 状态枚举 
 * 这表示一个“AT 命令序列”的执行状态 (等待、成功、失败)
 */
typedef enum
{
	WIFI_COMM_WAIT,    // 正在通信中 (等待响应)
	WIFI_COMM_OK,      // 命令序列执行成功
	WIFI_COMM_FAIL,    // 命令序列执行失败 (超时或 ERROR)
} WifiCommState_t;


/**
 *******************************************************************************
 * @brief (L2) 初始化 WiFi 模块 (非阻塞状态机)
 * @brief 执行 AT+RST, ATE0, AT+CWMODE=1 等初始化序列。
 * @brief *必须* 在主循环中被 L3 反复调用，直到返回 OK 或 FAIL。
 * @param None
 * @return WifiCommState_t: 返回当前状态 (WAIT, OK, FAIL)
 *******************************************************************************
 */
WifiCommState_t WifiAt_InitModule(void);

/**
 *******************************************************************************
 * @brief (L2) 连接 WiFi 热点 (非阻塞状态机)
 * @brief 执行 AT+CWJAP="..." 命令序列。
 * @brief *必须* 在主循环中被 L3 反复调用。
 * @param None
 * @return WifiCommState_t: 返回当前状态 (WAIT, OK, FAIL)
 *******************************************************************************
 */
WifiCommState_t WifiAt_ConnectHotspot(void);

/**
 *******************************************************************************
 * @brief (L2) 连接到 IoT 服务器 (非阻塞状态机)
 * @brief 执行 AT+MQTTUSERCFG, AT+MQTTCONN, AT+MQTTSUB 等序列。
 * @brief *必须* 在主循环中被 L3 反复调用。
 * @param None
 * @return WifiCommState_t: 返回当前状态 (WAIT, OK, FAIL)
 *******************************************************************************
 */
WifiCommState_t WifiAt_ConnectServer(void);

/**
 *******************************************************************************
 * @brief (L2) 与 IoT 服务器通信 (非阻塞状态机)
 * @brief 循环处理: 检查下发消息 (thing/property/set), 
 * @brief 回复ACK, 上报传感器数据, 同步NTP时间。
 * @brief *必须* 在主循环中被 L3 反复调用。
 * @param None
 * @return WifiCommState_t: 返回当前状态 (WAIT, OK, FAIL)
 *******************************************************************************
 */
WifiCommState_t WifiAt_CommServer(void);

#endif /* _WIFI_AT_DRIVER_H_ */