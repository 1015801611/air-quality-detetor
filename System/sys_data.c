/**
 * @file      sys_data.c
 * @author    Brav(Brav@brav.org)
 * @brief     Thread-safe system data management using the Blackboard pattern.
 * @version   1.0
 * @date      2025-11-22
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#include "gd32f30x.h"
#include <string.h>
#include "sys_data.h"
#include <stddef.h> // Required for NULL

/*==================================================================================================
*                                      CRITICAL SECTION MACROS
==================================================================================================*/

// These macros provide a placeholder for platform-specific critical section implementation.
// For ARM Cortex-M, these are typically implemented with __disable_irq() and __enable_irq().
#define ENTER_CRITICAL() __disable_irq()
#define EXIT_CRITICAL()  __enable_irq()

/*==================================================================================================
*                                       PRIVATE DATA STRUCTURES
==================================================================================================*/

/**
 * @brief Private structure to hold all application data.
 *        This structure is not exposed outside this file.
 */
typedef struct {
    // PM2.5 Sensor Data
    struct {
        uint16_t pm25_val;
        SysSensorState_t state;
    } pm25;
    // [新增] 完整 PM2.5 数据缓存
    struct {
        Pm25SensorData_t data;
        SysSensorState_t state;
    } full_pm25;

    // SHT20 Sensor Data
    struct {
        float temperature;
        float humidity;
        SysSensorState_t state;
    } sht20;

    // Battery Data
    struct {
        uint16_t voltage;
        uint8_t level;
        BatteryState_t state;
    } battery;

    // RTC Time
    RtcTime_t rtc_time;

    // UI Refresh Flag
    bool ui_need_update;

    // System Emergency State
    bool emergency_flag;

    // --- UI and Key Event Data ---
    SysKeyEvent_t lastKeyEvent;
    SysKeyID_t    lastKeyID;
    SysUIPage_t   currentPage;
    bool          isScreenOn;
    //新增测试
    SysWifiState_t wifi_state;
} AppData_t;

/*==================================================================================================
*                                       STATIC (PRIVATE) VARIABLES
==================================================================================================*/

/**
 * @brief The single instance of the application data blackboard.
 */
static AppData_t s_appData = {0};

/**
 * @brief Function pointer for the emergency handler callback.
 */
static EmergencyCallback_t s_emergencyCb = NULL;
// ... 内部静态变量区域 ...


/*==================================================================================================
*                                      PUBLIC FUNCTION IMPLEMENTATIONS
==================================================================================================*/

// --- Emergency Control ---

void SysData_Register_EmergencyHandler(EmergencyCallback_t cb)
{
    s_emergencyCb = cb;
}

void SysData_Trigger_Emergency(void)
{
    ENTER_CRITICAL();
    s_appData.emergency_flag = true;
    EXIT_CRITICAL();

    if (s_emergencyCb != NULL)
    {
        s_emergencyCb();
    }
}

bool SysData_Get_EmergencyFlag(void)
{
    return s_appData.emergency_flag;
}


// --- PM2.5 Data ---

void SysData_Set_PM25(uint16_t val, SysSensorState_t state)
{
    ENTER_CRITICAL();
    if (s_appData.pm25.pm25_val != val || s_appData.pm25.state != state)
    {
        s_appData.pm25.pm25_val = val;
        s_appData.pm25.state = state;
        s_appData.ui_need_update = true;
    }
    EXIT_CRITICAL();
}

void SysData_Get_PM25(uint16_t *val, SysSensorState_t *state)
{
    if (val) *val = s_appData.pm25.pm25_val;
    if (state) *state = s_appData.pm25.state;
}

void SysData_Set_PmFullData(const Pm25SensorData_t *data, SysSensorState_t state)
{
    if (data == NULL) return;
    ENTER_CRITICAL();
    // 仅数据变动时更新，减少 UI 刷新
    if (memcmp(&s_appData.full_pm25.data, data, sizeof(Pm25SensorData_t)) != 0 || 
        s_appData.full_pm25.state != state)
    {
        s_appData.full_pm25.data = *data;
        s_appData.full_pm25.state = state;
        s_appData.ui_need_update = true;
    }
    EXIT_CRITICAL();
}

// [新增] 实现 Getter
void SysData_Get_PmFullData(Pm25SensorData_t *data, SysSensorState_t *state)
{
    ENTER_CRITICAL();
    if (data) *data = s_appData.full_pm25.data;
    if (state) *state = s_appData.full_pm25.state;
    EXIT_CRITICAL();
}
// --- SHT20 Temperature & Humidity Data ---

void SysData_Set_SHT20(float temp, float humi, SysSensorState_t state)
{
    ENTER_CRITICAL();
    if (s_appData.sht20.temperature != temp || s_appData.sht20.humidity != humi || s_appData.sht20.state != state)
    {
        s_appData.sht20.temperature = temp;
        s_appData.sht20.humidity = humi;
        s_appData.sht20.state = state;
        s_appData.ui_need_update = true;
    }
    EXIT_CRITICAL();
}

void SysData_Get_SHT20_Data(float *t, float *h, SysSensorState_t *state)
{
    if (t) *t = s_appData.sht20.temperature;
    if (h) *h = s_appData.sht20.humidity;
    if (state) *state = s_appData.sht20.state;
}


// --- Battery Data ---

void SysData_Set_Battery(uint16_t volt, uint8_t level, BatteryState_t state)
{
    ENTER_CRITICAL();
    if (s_appData.battery.voltage != volt || s_appData.battery.level != level || s_appData.battery.state != state)
    {
        s_appData.battery.voltage = volt;
        s_appData.battery.level = level;
        s_appData.battery.state = state;
        s_appData.ui_need_update = true;
    }
    EXIT_CRITICAL();
}

void SysData_Get_BatData(uint16_t *volt, uint8_t *level, BatteryState_t *state)
{
    if (volt) *volt = s_appData.battery.voltage;
    if (level) *level = s_appData.battery.level;
    if (state) *state = s_appData.battery.state;
}


// --- RTC Time Data ---

void SysData_Set_Time(RtcTime_t time)
{
    ENTER_CRITICAL();
    // Simple memory copy for struct comparison/assignment
    if (memcmp(&s_appData.rtc_time, &time, sizeof(RtcTime_t)) != 0)
    {
        s_appData.rtc_time = time;
        s_appData.ui_need_update = true;
    }
    EXIT_CRITICAL();
}

void SysData_Get_Time(RtcTime_t *time)
{
    if (time)
    {
        *time = s_appData.rtc_time;
    }
}


// --- UI Update Flag ---

void SysData_Set_UINeedUpdate(bool need)
{
    ENTER_CRITICAL();
    s_appData.ui_need_update = need;
    EXIT_CRITICAL();
}

bool SysData_Get_UINeedUpdate(void)
{
    bool need_update = s_appData.ui_need_update;
    if (need_update)
    {
        // Clear the flag after reading it to avoid redundant updates
        SysData_Set_UINeedUpdate(false);
    }
    return need_update;
}


// --- Key Event Data ---

void SysData_Set_KeyEvent(SysKeyID_t id, SysKeyEvent_t event)
{
    ENTER_CRITICAL();
    s_appData.lastKeyID = id;
    s_appData.lastKeyEvent = event;
    s_appData.ui_need_update = true;
    EXIT_CRITICAL();
}

bool SysData_Get_KeyEvent(SysKeyID_t *id, SysKeyEvent_t *event)
{
    bool event_pending = false;

    ENTER_CRITICAL();
    if (s_appData.lastKeyEvent != KEY_EVT_NONE)
    {
        if (id) *id = s_appData.lastKeyID;
        if (event) *event = s_appData.lastKeyEvent;
        
        // Read-and-Clear: Reset the event after reading
        s_appData.lastKeyEvent = KEY_EVT_NONE;
        event_pending = true;
    }
    EXIT_CRITICAL();

    return event_pending;
}


// --- UI Page Management ---

SysUIPage_t SysData_Get_CurrentPage(void)
{
    // Reading a single variable is often atomic, but locking ensures consistency.
    SysUIPage_t page;
    ENTER_CRITICAL();
    page = s_appData.currentPage;
    EXIT_CRITICAL();
    return page;
}

void SysData_Set_CurrentPage(SysUIPage_t page)
{
    ENTER_CRITICAL();
    if (s_appData.currentPage != page)
    {
        s_appData.currentPage = page;
        s_appData.ui_need_update = true;
    }
    EXIT_CRITICAL();
}
//wifi-ui测试
void SysData_Set_WifiState(SysWifiState_t state)
{
    ENTER_CRITICAL();
    if (s_appData.wifi_state != state)
    {
        s_appData.wifi_state = state;
        s_appData.ui_need_update = true; // 状态改变时触发 UI 刷新
    }
    EXIT_CRITICAL();
}


SysWifiState_t SysData_Get_WifiState(void)
{
    SysWifiState_t state;
    ENTER_CRITICAL();
    state = s_appData.wifi_state;
    EXIT_CRITICAL();
    return state;
}
uint8_t SysData_Get_PmHistory(Pm25HistoryData_t *pBuf, uint8_t maxLen)
{
    // 直接调用驱动层接口，无需加锁（因为是只读拷贝）
    // 如果 Pm25_GetHistory 内部没加锁，建议在此处加 ENTER_CRITICAL()
    return Pm25_GetHistory(pBuf, maxLen);
}