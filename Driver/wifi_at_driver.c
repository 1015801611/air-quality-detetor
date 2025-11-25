/**
 *******************************************************************************
 * @file    wifi_at_driver.c
 * @brief   L2 - AT 指令驱动层 (AT Command Driver) 的实现
 * @author  (你的名字)
 * @date    2025-11-18
 *
 * @brief
 * 实现了 L2 AT 指令驱动层的具体功能，即“AT 指令状态机引擎”。
 * * * 核心: AtCmdHandle()
 * 这是你设计的非阻塞状态机，它被 L2 的所有公共 API 共享和驱动。
 * * * 依赖:
 * - L1 (wifi_drv.c): 使用 WifiDrv_SendString() 和 WifiDrv_Read()
 * - 外设驱动 (systick, rtc, led, rh, ntc): 用于获取时间和数据
 *
 * * 职责:
 * 将 L1 的原始字节流 (通过 LwRB) 转换为结构化的 AT 响应，
 * 并执行超时、重试等逻辑。
 *******************************************************************************
 */

#include "wifi_at_driver.h"
#include "wifi_drv.h"     // 依赖 L1
#include "delay.h"
#include "rtc_drv.h"      // (你的依赖)
#include "RTT_Debug.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>


/* L2 的私有解析缓冲区，用于暂存从 LwRB 读出的数据 */
static char g_recvStrBuf[WIFI_MAX_BUF_SIZE];
static uint32_t g_pktRcvdLen; // 当前 g_recvStrBuf 中的有效数据长度

/**
 *******************************************************************************
 * @brief (L2-私有) 清空 L2 的接收缓冲区
 *******************************************************************************
 */
static void ClearRecvWifiStr(void)
{
	memset(g_recvStrBuf, 0, WIFI_MAX_BUF_SIZE);
    g_pktRcvdLen = 0; // 重置长度
}

/**
 *******************************************************************************
 * @brief (L2-私有) AT 命令信息结构体 (你的原始定义)
 *******************************************************************************
 */
typedef struct {
    char *cmd;          // 要发送的AT命令
    char *rsp;          // 期望的应答数据
    uint32_t timeoutMs; // 超时时间
	uint8_t retryCount; // 重试次数
} AtCmdInfo_t;

/**
 *******************************************************************************
 * @brief L2 的核心 - 非阻塞 AT 命令状态机 (AtCmdHandle)
 * @brief 你的原始设计，现已适配 LwRB。
 *
 * @param cmd: [输入] 要发送的AT命令 (如果为NULL，则只等待响应)
 * @param rsp: [输入] 期望的响应字符串 (用于 strstr 匹配)
 * @param timeoutMs: [输入] 超时时间
 * @param retryCount: [输入] 重试次数
 *
 * @return WifiCommState_t:
 * @retval WIFI_COMM_WAIT: 正在等待响应
 * @retval WIFI_COMM_OK:   在超时前匹配到了 rsp
 * @retval WIFI_COMM_FAIL: 超时或重试失败
 *******************************************************************************
 */
static WifiCommState_t AtCmdHandle(char *cmd, char *rsp, uint32_t timeoutMs, uint8_t retryCount)
{
	static WifiCommState_t s_commState = WIFI_COMM_OK; 
	static uint64_t s_sendCmdTime; 
	static uint8_t s_retryCount; 
	
    /* 状态机入口：如果不在等待状态，说明是新命令的开始 */
	if (s_commState != WIFI_COMM_WAIT)
	{
		if (cmd != NULL)
		{
            /* 1. 调用 L1 发送数据 (阻塞式发送) */
			WifiDrv_SendString(cmd);
		}
		s_commState = WIFI_COMM_WAIT;    // 进入等待状态
		s_sendCmdTime = Systick_GetRunTime_ms(); // 记录开始时间
		s_retryCount = 0;
	}
	else /* 状态机执行中：正在等待响应 */
	{
        /* 2. 检查超时 */
		if ((Systick_GetRunTime_ms() - s_sendCmdTime) < timeoutMs) 
		{
            /* * 3. 关键修改：从 L1 的 LwRB 读数据 * */
            /* 尝试从 LwRB 读取数据，拼接到 L2 缓冲区的末尾 */
            uint16_t readLen = WifiDrv_Read((uint8_t*)g_recvStrBuf + g_pktRcvdLen, 
                                            WIFI_MAX_BUF_SIZE - 1 - g_pktRcvdLen);
            
            if (readLen > 0)
            {
                g_pktRcvdLen += readLen;
                g_recvStrBuf[g_pktRcvdLen] = '\0'; // 确保字符串结尾

				// =================================================
                // 【在这里添加打印】
                // 打印刚刚读取到的那一部分数据
                // =================================================
               DBG_log("RX << %s\n", (char*)(g_recvStrBuf + g_pktRcvdLen - readLen));
                
                // 如果你想看当前完整的缓冲区内容，也可以用这个：
                // printf("RX Buffer: %s\n", g_recvStrBuf);
            }

            /* 4. 检查响应 */
			if (g_pktRcvdLen != 0)
			{
                /* 5. 匹配期望的字符串 */
				if (strstr(g_recvStrBuf, rsp) != NULL) 
				{
					s_commState = WIFI_COMM_OK; // 成功
					s_retryCount = 0;
				}
                /* * 注意: 你的原始逻辑在外部调用 ClearRecvWifiStr()，
                 * 意味着每次 AtCmdHandle 返回后，缓冲区都会被清空。
                 * * 优化建议 (已包含在上面): 
                 * 将 WifiDrv_Read 的数据累加到 g_recvStrBuf 中，
                 * 这样可以处理被 LwRB 分割开的响应 (例如 "O" 和 "K")。
                 * ClearRecvWifiStr() 只应在状态机切换时 (OK 或 FAIL)
                 * 由外部的 WifiAt_... 函数调用。
                 */
			}
            /* (如果没匹配到，保持 WIFI_COMM_WAIT 状态，等待更多数据或超时) */
		}
		else /* 6. 超时处理 */
		{
			if (s_retryCount < retryCount) 
			{
				s_retryCount++;
				if (cmd != NULL)
				{
					WifiDrv_SendString(cmd); // 重发命令
				}
				s_sendCmdTime = Systick_GetRunTime_ms(); // 重置超时时间
			}
			else
			{
				s_commState = WIFI_COMM_FAIL; // 重试次数用尽，失败
				s_retryCount = 0;
			}
		}
	}
	return s_commState; 
}


/* * ===================================================================
 * 以下所有 AT 命令表、解析函数、和状态机实现
 * 均从你的 test-wifi_app.c 平移过来，没有改动。
 * 它们现在是 L2 层的“私有”实现细节。
 * ===================================================================
 */
 
/* --- (L2-私有) AT 命令表: 初始化 --- */
static AtCmdInfo_t g_initModuleCmd[] = {
    {
		.cmd = "AT+RST\r\n",
		.rsp = "OK",
		.timeoutMs = 3000,
		.retryCount = 3,
	},
	{
		.cmd = NULL,
		.rsp = "XXXX",
		.timeoutMs = 3000,
	},	
	{
		.cmd = "ATE0\r\n",
		.rsp = "OK",
		.timeoutMs = 500,
		.retryCount = 3,
	},
	{
		.cmd = "AT+CWMODE=1\r\n",
		.rsp = "OK",
		.timeoutMs = 500,
	},
};
typedef enum {AT_RST, AT_RST_DELAY, AT_E0, AT_CWMODE_1, } AtInitModuleCmd_t; 




/* --- (L2-私有) AT 命令表: 连接热点 --- */
static AtCmdInfo_t g_ConnectHotspotCmd[] = { 
    {
		.cmd = "AT+CWJAP=\"testwifi\",\"12345678\"\r\n",   // 这里的\是给编译器用的
		.rsp = "GOT IP",
		.timeoutMs = 15000,
		.retryCount = 3
	},
	{
		.cmd = NULL,
		.rsp = "XXX",
		.timeoutMs = 5000,
		.retryCount = 0
	}, 
};
typedef enum { AT_CWJAP_SSID_PWD, AT_CWJAP_DELAY, } AtConnectHotspotCmd_t; 

/* --- (L2-私有) AT 命令表: 连接服务器 --- */
static AtCmdInfo_t g_connectServerCmd[] = { 
    {
		.cmd = "AT+MQTTUSERCFG=0,1,\"435GugJX6p\",\"435GugJX6p\",\"version=2018-10-31&res=products%2F435GugJX6p%2Fdevices%2F435GugJX6p&et=2077891200&method=md5&sign=vFeV5Lcxkskp4r9GZuS13g%3D%3D\",0,0,\"\"\r\n",
        /*
		AT+MQTTUSERCFG=0,1,"board1","K46zTG3aay","version=2018-10-31&res=products%2FK46zTG3aay%2Fdevices%2Fboard1&et=1800501704&method=md5&sign=iXbDuD0%2BRGx6x6lWytZg9g%3D%3D",0,0,""
		*/
		.rsp = "OK",
		.timeoutMs = 300,	
		.retryCount = 3
	},
	{
		.cmd = "AT+MQTTCONN=0,\"mqtts.heclouds.com\",1883,1\r\n",
		.rsp = "OK",
		.timeoutMs = 2000,
		.retryCount = 3
	},
	{
		.cmd = "AT+CIPSNTPCFG=1,8,\"cn.ntp.org.cn\",\"ntp.sjtu.edu.cn\"\r\n",
		.rsp = "OK",
		.timeoutMs = 200,
	},
	{
        .cmd = "AT+MQTTSUB=0,\"$sys/435GugJX6p/435GugJX6p/thing/property/set\",0\r\n",
		.rsp = "OK",
		.timeoutMs = 500,
		.retryCount = 3
	},
};
typedef enum { AT_MQTTUSERCFG = 0, AT_MQTTCONN, AT_SNTPCFG, AT_SUB_SET, } AtConnectServerCmd_t; 

/* --- (L2-私有) AT 命令表: 通信 --- */
#if 0
static AtCmdInfo_t g_commServerCmd[] = { 
    {
		.cmd = NULL,
		.rsp = "thing/property/set",
		.timeoutMs = 1,
	},
	{
		.cmd = "AT+MQTTPUB=0,\"$sys/435GugJX6p/435GugJX6p/thing/property/set_reply\",\"{\\\"id\\\":\\\"%s\\\"\\,\\\"code\\\":200\\,\\\"msg\\\":\\\"success\\\"}\",0,0\r\n",
		.rsp = "OK",
		.timeoutMs = 5000,	
		.retryCount = 3
	},	
	{
        .cmd = "AT+MQTTPUB=0,\"$sys/435GugJX6p/435GugJX6p/thing/property/post\",\"{\\\"id\\\":\\\"472581\\\"\\,\\\"params\\\": {\\\"temp\\\": {\\\"value\\\":%.1f}\\,\\\"humi\\\": {\\\"value\\\":%d}}}\",0,0\r\n",
        /* 特别注意：转义字符\的数量 \\\"id\\\",三个\，一个是给编译器转义 " 用的,一个是给模组用的，另外一个是给模组需要的那个\编译转义用的
		AT+MQTTPUB=0,"$sys/K46zTG3aay/board1/thing/property/post","{\"id\":\"123\"\,\"params\": {\"temp\": {\"value\":27.6}\,\"humi\": {\"value\":61}}}",0,0
		*/
		.rsp = "OK",
		.timeoutMs = 500,	
		.retryCount = 3
	},
	{
		.cmd = "AT+CIPSNTPTIME?\r\n",
		.rsp = "OK",
		.timeoutMs = 500,
	}, 
};
typedef enum { AT_SUB_SET_CHECK = 0, AT_SUB_SET_REPLY,  AT_MQTTPUB_SENSOR,  AT_SNTPTIME } AtCommServerCmd_t; 
#define MQTT_PUB_SENSOR_PERIOD   3000UL 
#define SNTP_REQ_PERIOD          3000UL 
#endif 
/* --- (L2-私有) SNTP 时间解析 (你的函数) --- */
/*static void UpdateTimeBySntp(char *recvStrBuf) {  }*/

/* --- (L2-私有) MQTT JSON 解析 (你的函数) --- */
/* typedef struct {} MqttLedData_t; */
/* bool ParseMqttLedMessage(const char *msg, MqttLedData_t *data) {  } */


/* * ===================================================================
 * L2 的公共 API 实现
 * 这些函数被 L3 (wifi_app) 调用。
 * 它们是你原始 static 函数的“公开”版本。
 * 它们是 AtCmdHandle() 的“状态机封装”。
 * ===================================================================
 */

/**
 *******************************************************************************
 * @brief (L2) 你的 InitWifiModule, 现在是 L2 的 API
 *******************************************************************************
 */
WifiCommState_t WifiAt_InitModule(void)
{
	WifiCommState_t commState;
	static AtInitModuleCmd_t s_cmdType = AT_RST; 
	
	switch (s_cmdType)
	{
		case AT_RST:
			commState = AtCmdHandle(g_initModuleCmd[AT_RST].cmd, g_initModuleCmd[AT_RST].rsp, 
						g_initModuleCmd[AT_RST].timeoutMs, g_initModuleCmd[AT_RST].retryCount);
			ClearRecvWifiStr();
			if (commState == WIFI_COMM_OK)
			{
				s_cmdType = AT_RST_DELAY;
			}
			if (commState == WIFI_COMM_FAIL)
			{
				return WIFI_COMM_FAIL;
			}
			break;
		case AT_RST_DELAY:
			commState = AtCmdHandle(g_initModuleCmd[AT_RST_DELAY].cmd, g_initModuleCmd[AT_RST_DELAY].rsp, 
						g_initModuleCmd[AT_RST_DELAY].timeoutMs, g_initModuleCmd[AT_RST_DELAY].retryCount);
			ClearRecvWifiStr();
			if (commState == WIFI_COMM_OK)
			{
				s_cmdType = AT_E0;
			}
			if (commState == WIFI_COMM_FAIL)
			{
				s_cmdType = AT_E0;
			}
			break;
		case AT_E0:
            /* ... ( 'AT_E0' case 逻辑, 记得调用 ClearRecvWifiStr()) ... */
            commState = AtCmdHandle(g_initModuleCmd[AT_E0].cmd, g_initModuleCmd[AT_E0].rsp, 
						g_initModuleCmd[AT_E0].timeoutMs, g_initModuleCmd[AT_E0].retryCount);
			ClearRecvWifiStr();
			if (commState == WIFI_COMM_OK)
			{
				s_cmdType = AT_CWMODE_1;
			}
			if (commState == WIFI_COMM_FAIL)
			{
				s_cmdType = AT_RST;
				return WIFI_COMM_FAIL;
			}
			break;
		case AT_CWMODE_1:
            /* ... ('AT_CWMODE_1' case 逻辑) ... */
           commState = AtCmdHandle(g_initModuleCmd[AT_CWMODE_1].cmd, g_initModuleCmd[AT_CWMODE_1].rsp, 
						g_initModuleCmd[AT_CWMODE_1].timeoutMs, g_initModuleCmd[AT_CWMODE_1].retryCount);
			ClearRecvWifiStr();
			if (commState == WIFI_COMM_OK)
			{
				s_cmdType = AT_RST;
				return WIFI_COMM_OK;
			}
			if (commState == WIFI_COMM_FAIL)
			{
				s_cmdType = AT_RST;
				return WIFI_COMM_FAIL;
			}
			break;
		default:
			break;
	}
	return WIFI_COMM_WAIT; 
}

/**
 *******************************************************************************
 * @brief (L2) 你的 ConnectWifiHotspot, 现在是 L2 的 API
 *******************************************************************************
 */
WifiCommState_t WifiAt_ConnectHotspot(void)
{
    WifiCommState_t commState;
	static AtConnectHotspotCmd_t s_cmdType = AT_CWJAP_SSID_PWD;
	switch (s_cmdType)
	{		
		case AT_CWJAP_SSID_PWD:
			commState = AtCmdHandle(g_ConnectHotspotCmd[AT_CWJAP_SSID_PWD].cmd, g_ConnectHotspotCmd[AT_CWJAP_SSID_PWD].rsp, 
								 g_ConnectHotspotCmd[AT_CWJAP_SSID_PWD].timeoutMs, g_ConnectHotspotCmd[AT_CWJAP_SSID_PWD].retryCount);
			ClearRecvWifiStr();
			if (commState == WIFI_COMM_OK)
			{
				s_cmdType = AT_CWJAP_DELAY;
			}
			if (commState == WIFI_COMM_FAIL)
			{
				return WIFI_COMM_FAIL;
			}
			break;
		case AT_CWJAP_DELAY:
			commState = AtCmdHandle(g_ConnectHotspotCmd[AT_CWJAP_DELAY].cmd, g_ConnectHotspotCmd[AT_CWJAP_DELAY].rsp, 
								 g_ConnectHotspotCmd[AT_CWJAP_DELAY].timeoutMs, g_ConnectHotspotCmd[AT_CWJAP_DELAY].retryCount);
			ClearRecvWifiStr();
			if (commState == WIFI_COMM_OK)
			{
				s_cmdType = AT_CWJAP_SSID_PWD;
				return WIFI_COMM_OK;
			}
			else if (commState == WIFI_COMM_FAIL)
			{
				s_cmdType = AT_CWJAP_SSID_PWD;
				return WIFI_COMM_OK;
			}
			break;		
		default:
			break;
	}
	return WIFI_COMM_WAIT;	
}

/**
 *******************************************************************************
 * @brief (L2) 你的 ConnectIotServer, 现在是 L2 的 API
 *******************************************************************************
 */
WifiCommState_t WifiAt_ConnectServer(void)
{
    WifiCommState_t commState;
	static AtConnectServerCmd_t s_cmdType = AT_MQTTUSERCFG;
	switch (s_cmdType)
	{
		case AT_MQTTUSERCFG:
			commState = AtCmdHandle(g_connectServerCmd[AT_MQTTUSERCFG].cmd, g_connectServerCmd[AT_MQTTUSERCFG].rsp, 
								 g_connectServerCmd[AT_MQTTUSERCFG].timeoutMs, g_connectServerCmd[AT_MQTTUSERCFG].retryCount);
			ClearRecvWifiStr();
			if (commState == WIFI_COMM_OK)
			{
				s_cmdType = AT_MQTTCONN;
			}
			if (commState == WIFI_COMM_FAIL)
			{
				return WIFI_COMM_FAIL;
			}
			break;	
		case AT_MQTTCONN:
			commState = AtCmdHandle(g_connectServerCmd[AT_MQTTCONN].cmd, g_connectServerCmd[AT_MQTTCONN].rsp, 
								 g_connectServerCmd[AT_MQTTCONN].timeoutMs, g_connectServerCmd[AT_MQTTCONN].retryCount);
			ClearRecvWifiStr();
			if (commState == WIFI_COMM_OK)
			{
				s_cmdType = AT_SNTPCFG;
			}
			if (commState == WIFI_COMM_FAIL)
			{
				s_cmdType = AT_MQTTUSERCFG;
				return WIFI_COMM_FAIL;
			}
			break;	
		case AT_SNTPCFG:
			commState = AtCmdHandle(g_connectServerCmd[AT_SNTPCFG].cmd, g_connectServerCmd[AT_SNTPCFG].rsp, 
								 g_connectServerCmd[AT_SNTPCFG].timeoutMs, g_connectServerCmd[AT_SNTPCFG].retryCount);
			ClearRecvWifiStr();
			if (commState == WIFI_COMM_OK)
			{
				s_cmdType = AT_SUB_SET;
			}
			if (commState == WIFI_COMM_FAIL)
			{
				s_cmdType = AT_MQTTUSERCFG;
				return WIFI_COMM_FAIL;
			}
			break;
		case AT_SUB_SET:
			commState = AtCmdHandle(g_connectServerCmd[AT_SUB_SET].cmd, g_connectServerCmd[AT_SUB_SET].rsp, 
								 g_connectServerCmd[AT_SUB_SET].timeoutMs, g_connectServerCmd[AT_SUB_SET].retryCount);
			ClearRecvWifiStr();
			if (commState == WIFI_COMM_OK)
			{
				s_cmdType = AT_MQTTUSERCFG;
				return WIFI_COMM_OK;
			}
			if (commState == WIFI_COMM_FAIL)
			{
				s_cmdType = AT_MQTTUSERCFG;
				return WIFI_COMM_FAIL;
			}
			break;	
		default:
			break;
	}
	return WIFI_COMM_WAIT;
}

/**
 *******************************************************************************
 * @brief (L2) 你的 CommIotServer, 现在是 L2 的 API
 *******************************************************************************
 */
/*
WifiCommState_t WifiAt_CommServer(void)
{
    static WifiCommState_t s_commState = WIFI_COMM_OK;
	static AtCommServerCmd_t s_cmdType = AT_SUB_SET_CHECK;
	char cmdStrBuf[256] = {0};
	static uint64_t lastPubSysTime = 0;
	static uint64_t lastSntpSysTime = 0;
	static MqttLedData_t s_ledData;  
	
	switch (s_cmdType)
	{
		case AT_SUB_SET_CHECK:
			s_commState = AtCmdHandle(g_commServerCmd[AT_SUB_SET_CHECK].cmd, g_commServerCmd[AT_SUB_SET_CHECK].rsp, 
								 g_commServerCmd[AT_SUB_SET_CHECK].timeoutMs, g_commServerCmd[AT_SUB_SET_CHECK].retryCount);

			if (s_commState == WIFI_COMM_OK)
			{
				ParseMqttLedMessage(g_recvStrBuf, &s_ledData);
				s_ledData.led_state ? TurnOnLed(s_ledData.led_number - 1) : TurnOffLed(s_ledData.led_number - 1);
				ClearRecvWifiStr();
				s_cmdType = AT_SUB_SET_REPLY;
			}
			if (s_commState == WIFI_COMM_FAIL)
			{
				ClearRecvWifiStr();
				s_cmdType = AT_MQTTPUB_SENSOR;
			}			
			break;	
		case AT_SUB_SET_REPLY:
			sprintf(cmdStrBuf, g_commServerCmd[AT_SUB_SET_REPLY].cmd, s_ledData.id);
			memset(&s_ledData, 0, sizeof(s_ledData));
			s_commState = AtCmdHandle(cmdStrBuf, g_commServerCmd[AT_SUB_SET_REPLY].rsp, 
								 g_commServerCmd[AT_SUB_SET_REPLY].timeoutMs, g_commServerCmd[AT_SUB_SET_REPLY].retryCount);

			if (s_commState == WIFI_COMM_OK)
			{
				ClearRecvWifiStr();
				s_cmdType = AT_MQTTPUB_SENSOR;
			}
			if (s_commState == WIFI_COMM_FAIL)
			{
				ClearRecvWifiStr();
				s_cmdType = AT_MQTTPUB_SENSOR;
			}			
			break;				

		case AT_MQTTPUB_SENSOR:
			if (s_commState != WIFI_COMM_WAIT)
			{
				if ((Systick_GetRunTime_ms() - lastPubSysTime) < MQTT_PUB_SENSOR_PERIOD)
				{
					s_cmdType = AT_SUB_SET_CHECK;
					break;	 // 从case退出				
				}
				else 
				{
					lastPubSysTime = Systick_GetRunTime_ms();
				}

			}
			
			sprintf(cmdStrBuf, g_commServerCmd[AT_MQTTPUB_SENSOR].cmd, GetTempData(), GetHumiData());
			s_commState = AtCmdHandle(cmdStrBuf, g_commServerCmd[AT_MQTTPUB_SENSOR].rsp, 
								 g_commServerCmd[AT_MQTTPUB_SENSOR].timeoutMs, g_commServerCmd[AT_MQTTPUB_SENSOR].retryCount);
			ClearRecvWifiStr();
			if (s_commState == WIFI_COMM_OK)
			{
				s_cmdType = AT_SNTPTIME;
			}
			if (s_commState == WIFI_COMM_FAIL)
			{
				s_cmdType = AT_SNTPTIME;
				return WIFI_COMM_FAIL;
			}
			break;		
		case AT_SNTPTIME:
			if (s_commState != WIFI_COMM_WAIT)
			{
				if ((Systick_GetRunTime_ms() - lastSntpSysTime) < SNTP_REQ_PERIOD)
				{
					s_cmdType = AT_SUB_SET_CHECK;
					break;	 // 从case退出				
				}
				else 
				{
					lastSntpSysTime = Systick_GetRunTime_ms();
				}

			}
			
			s_commState = AtCmdHandle(g_commServerCmd[AT_SNTPTIME].cmd, g_commServerCmd[AT_SNTPTIME].rsp, 
								 g_commServerCmd[AT_SNTPTIME].timeoutMs, g_commServerCmd[AT_SNTPTIME].retryCount);

			if (s_commState == WIFI_COMM_OK)
			{
				UpdateTimeBySntp(g_recvStrBuf);
				ClearRecvWifiStr();
				s_cmdType = AT_SUB_SET_CHECK;
				return WIFI_COMM_OK;
			}
			if (s_commState == WIFI_COMM_FAIL)
			{
				ClearRecvWifiStr();
				s_cmdType = AT_SUB_SET_CHECK;
				return WIFI_COMM_FAIL;
			}
			break;
		default:
			break;
	}
	return WIFI_COMM_WAIT;
}
*/