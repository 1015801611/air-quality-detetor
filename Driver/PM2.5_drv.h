#ifndef _PM25_DRV_H_
#define _PM25_DRV_H_

#include <stdint.h>
#include <stdbool.h>

typedef struct
{
	uint16_t pm1p0Conc;   // PM1.0颗粒物浓度
	uint16_t pm2p5Conc;   // PM2.5颗粒物浓度
	uint16_t pm10Conc;    // PM10颗粒物浓度
	uint16_t pm0p3Num;   // PM0.3颗粒物个数
	uint16_t pm0p5Num;   // PM0.5颗粒物个数
	uint16_t pm1p0Num;   // PM1.0颗粒物个数
	uint16_t pm2p5Num;   // PM2.5颗粒物个数
	uint16_t pm5p0Num;   // PM5.0颗粒物个数
	uint16_t pm10Num;    // PM10颗粒物个数
} Pm25SensorData_t;

typedef enum 
{
	EXCELLENT,     // 小于等于35
	GOOD,          // 小于等于75
	MILD,         // 小于等于115
	MODERATE,    // 小于等于150
	SEVERE,       // 小于等于250
	TERRIBLE,    // 大于250
	OTHERINDEX
} AirQualityLevel_t;


void Pm25DrvInit(void);
void Pm25DrvTest(void);
bool GetPm25Data(Pm25SensorData_t *sensorData);
void Pm25DrvProc(void);
void TurnOnPm25Power(void);
void TurnOffPm25Power(void);
AirQualityLevel_t GetPm25Level(uint16_t pm2p5Conc);
#endif
