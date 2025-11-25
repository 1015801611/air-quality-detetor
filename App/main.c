#include "delay.h"     // 延时模块
#include "soft_i2c.h"  // I2C 模块
#include "sht20.h"     // SHT20 模块
#include "PM2.5_drv.h"
#include "SEGGER_RTT.h" // <-- 1. 包含 RTT 头文件
/**
 * @brief 主函数
 */
int main()
{
    // 6. 定义用于存储最终数据的变量
    float temperature_data;
    float humidity_data;
    uint8_t sht20_status; // 用于接收状态机的返回值
    uint64_t  pm25_task_time =0 ;
    /* 1. 初始化延时系统 (DWT 和 SysTick) */
    DelayInit();
    
    /* 2. 初始化 SHT20 (这也会初始化 I2C GPIO) */
    SHT20_Init(); 
    
    /* 3.调用 SEGGER 提供的 RTT 初始化函数 */
    SEGGER_RTT_Init();
    
    /* 4. RTT 初始化完成, 现在可以安全地打印 */
    SEGGER_RTT_printf(0, "--- System Init Complete ---\r\n");
    
    /* 5. 执行软复位并等待SHT20就绪 */
    SEGGER_RTT_printf(0, "SHT20 Soft Reset...\r\n");
    SHT20_SoftReset();

    Pm25DrvInit();
    
    // (關鍵) 為您的 pm2.5 任務設置第一個目標時間
    // 設置為 "1 秒鐘之後"
    pm25_task_time = GetSysRunTime() + 1000;
    while(1)
    {
        // 7. 【核心】在主循环中不断运行 SHT20 状态机
        //    这个函数是非阻塞的, 它内部管理所有时序。
        //    必须在循环中被反复调用！
        sht20_status = SHT20_Run_StateMachine(&temperature_data, &humidity_data);
        
        // 8. 检查状态机是否返回 "数据就绪"
        //    (SHT20_Run_StateMachine 内部已处理了所有错误和延时)
        if (sht20_status == SHT20_DATA_READY) 
        {
            // 只有在新数据准备好时才打印
            // (根据驱动设置, 这大约每 1 秒发生一次)
            
            SEGGER_RTT_printf(0, "---------------------\r\n");
            
            // 打印温度
            SEGGER_RTT_printf(0, "Temp: %d.%02d C\r\n", 
                (int)temperature_data, 
                (int)((temperature_data - (int)temperature_data) * 100));
            
            // 打印湿度
            SEGGER_RTT_printf(0, "RH: %d.%02d %%\r\n", 
                (int)humidity_data, 
                (int)((humidity_data - (int)humidity_data) * 100));
        }
        Pm25DrvProc();
    
          if ( GetSysRunTime() >= pm25_task_time )
        {
            // 設置下一個 1000ms 的目標
           pm25_task_time += 1000;                   
           // 運行任務
           Pm25DrvTest();
        }      
   

      
    } 
}
