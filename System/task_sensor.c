/**
 * @file    task_sensor.c
 * @brief   Sensor task layer implementation (Updated).
 */

#include "task_sensor.h"
#include "sys_data.h"
#include "sht20.h"
#include "PM2.5_drv.h"
#include "battery_drv.h"

/* Shadow Cache */
static float s_cacheSht20Temp = 0.0f;
static float s_cacheSht20Humi = 0.0f;
static sht20_status_t s_cacheSht20Status = SHT20_PROCESS_BUSY;

void Task_Driver_Poll(void *arg)
{
    (void)arg; 
    Pm25_Poll();
    Bat_Poll();
}

void Task_Sht20_Process(void *arg)
{
    (void)arg; 
    float t, h;
    sht20_status_t ret = SHT20_Run_StateMachine(&t, &h);

    if (ret == SHT20_DATA_READY)
    {
        s_cacheSht20Temp = t;
        s_cacheSht20Humi = h;
        s_cacheSht20Status = SHT20_OK;
    }
    else if (ret == SHT20_PROCESS_ERROR)
    {
        s_cacheSht20Status = SHT20_PROCESS_ERROR;
    }
}

void Task_Sensor_Update(void *arg)
{
    (void)arg; 

    // 1. SHT20
    if (s_cacheSht20Status == SHT20_OK)
    {
        SysData_Set_SHT20(s_cacheSht20Temp, s_cacheSht20Humi, SENSOR_STATE_OK);
    }
    else if (s_cacheSht20Status == SHT20_PROCESS_ERROR)
    {
        SysData_Set_SHT20(0.0f, 0.0f, SENSOR_STATE_ERROR);
    }
    
    // 2. PM2.5 [修复逻辑]
   // 2. PM2.5
    Pm25SensorData_t pmData;
    pm25_status_t pmStatus = Pm25_GetData(&pmData);
    
    if (pmStatus == PM25_OK)
    {
        // 更新简略版 (兼容旧代码)
        SysData_Set_PM25(pmData.pm2p5Conc, SENSOR_STATE_OK);
        
        // [新增] 更新完整版 (给详情页用)
        SysData_Set_PmFullData(&pmData, SENSOR_STATE_OK);
    }
    else if (pmStatus == PM25_WARMING_UP)
    {
        SysData_Set_PM25(0, SENSOR_STATE_BUSY);
        // FullData 可以保持不变或设为 0，视需求定
    }
    else 
    {
        SysData_Set_PM25(0, SENSOR_STATE_ERROR);
        SysData_Set_PmFullData(&pmData, SENSOR_STATE_ERROR);
    }

    // 3. Battery
    uint16_t batVolt = Bat_GetVoltage_mV();
    uint8_t batLevel = Bat_GetLevel(); 
    SysData_Set_Battery(batVolt, batLevel, BATTERY_NOT_CHARGE); 
}