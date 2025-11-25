#ifndef __SYS_DATA_H__
#define __SYS_DATA_H__

#include <stdint.h>
#include <stdbool.h>
#include "PM2.5_drv.h"
#include "battery_drv.h"
#include "sht20.h"
#include "rtc_drv.h"

/*==================================================================================================
*                                          PUBLIC ENUMS
==================================================================================================*/

/** @brief Represents the state of a sensor. */
typedef enum {
    SENSOR_STATE_OK = 0,
    SENSOR_STATE_ERROR,
    SENSOR_STATE_BUSY,
} SysSensorState_t;

/** @brief Defines the types of key events the system can handle. */
typedef enum {
    KEY_EVT_NONE = 0,
    KEY_EVT_CLICK,
    KEY_EVT_DOUBLE,
    KEY_EVT_LONG_PRESS,
} SysKeyEvent_t;

/** @brief Defines unique identifiers for each physical key. */
typedef enum {
    KEY_ID_1 = 0,
    // Add other keys here if needed
    KEY_ID_MAX,
} SysKeyID_t;

/** @brief Defines the pages available in the user interface. */
typedef enum {
    PAGE_MAIN = 0,
    PAGE_PM25_CURR,
    PAGE_PM25_HIST,
    PAGE_NET_STAT,
    PAGE_PAIRING,
} SysUIPage_t;

// [新增] Wifi 连接状态
typedef enum {
    SYS_WIFI_DISCONNECTED = 0,
    SYS_WIFI_CONNECTING,
    SYS_WIFI_CONNECTED,
    SYS_WIFI_ERR,
} SysWifiState_t;

// ... API 声明 ...
void SysData_Set_WifiState(SysWifiState_t state);
SysWifiState_t SysData_Get_WifiState(void);
/** @brief Defines the function pointer type for an emergency callback. */
typedef void (*EmergencyCallback_t)(void);

/*==================================================================================================
*                                      API FUNCTION DECLARATIONS
==================================================================================================*/

// --- Emergency Control ---
void SysData_Register_EmergencyHandler(EmergencyCallback_t cb);
void SysData_Trigger_Emergency(void);
bool SysData_Get_EmergencyFlag(void);

// --- PM2.5 Data ---
void SysData_Set_PM25(uint16_t val, SysSensorState_t state);
void SysData_Get_PM25(uint16_t *val, SysSensorState_t *state);
// --- PM2.5 Full Data ---
void SysData_Set_PmFullData(const Pm25SensorData_t *data, SysSensorState_t state);
void SysData_Get_PmFullData(Pm25SensorData_t *data, SysSensorState_t *state);
/** @brief 获取历史记录 (UI层接口) */
uint8_t SysData_Get_PmHistory(Pm25HistoryData_t *pBuf, uint8_t maxLen);
// --- SHT20 Temperature & Humidity Data ---
void SysData_Set_SHT20(float temp, float humi, SysSensorState_t state);
void SysData_Get_SHT20_Data(float *t, float *h, SysSensorState_t *state);

// --- Battery Data ---
void SysData_Set_Battery(uint16_t volt, uint8_t level, BatteryState_t state);
void SysData_Get_BatData(uint16_t *volt, uint8_t *level, BatteryState_t *state);

// --- RTC Time Data ---
void SysData_Set_Time(RtcTime_t time);
void SysData_Get_Time(RtcTime_t *time);

// --- Key Event Data ---
void SysData_Set_KeyEvent(SysKeyID_t id, SysKeyEvent_t event);
bool SysData_Get_KeyEvent(SysKeyID_t *id, SysKeyEvent_t *event);

// --- UI Page Management ---
SysUIPage_t SysData_Get_CurrentPage(void);
void SysData_Set_CurrentPage(SysUIPage_t page);

// --- UI Update Flag ---
void SysData_Set_UINeedUpdate(bool need);
bool SysData_Get_UINeedUpdate(void);

#endif //__SYS_DATA_H__
