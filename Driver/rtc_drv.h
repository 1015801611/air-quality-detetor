/**
 *******************************************************************************
 * @file    rtc_drv.h
 * @brief   RTC (Real-Time Clock) Driver Header
 * @author  (Your Name)
 * @date    2025-11-22
 *
 * @brief
 *          Declares the public interface for the RTC driver and the time structure.
 *          This driver is adapted for the GD32F30x internal low-speed clock (IRC40K)
 *          and uses the standard time.h library for conversions.
 *******************************************************************************
 */

#ifndef  _RTC_DRV_H_
#define _RTC_DRV_H_

#include <stdint.h>

/**
 * @brief Custom calendar time structure.
 * @note  Decoupled from the standard library's `struct tm` to avoid hardware dependency.
 */
typedef struct {
    uint16_t year;      /*!< Year (e.g., 2025) */
    uint8_t  month;     /*!< Month (1 - 12) */
    uint8_t  day;       /*!< Day (1 - 31) */
    uint8_t  hour;      /*!< Hour (0 - 23) */
    uint8_t  minute;    /*!< Minute (0 - 59) */
    uint8_t  second;    /*!< Second (0 - 59) */
} RtcTime_t;


/**
 * @brief  Initializes the RTC hardware.
 * @note   Configures the clock source to the internal IRC40K. If it's the first
 *         power-on, it may set a default time.
 * @param  None
 * @return None
 */
void RTC_Init(void);

/**
 * @brief  Sets the current time of the RTC.
 * @note   Converts the calendar time to a timestamp and writes it to the RTC counter.
 * @param  time: [Input] Pointer to the time structure to be set.
 * @return None
 */
void RTC_SetTime(RtcTime_t *time);

/**
 * @brief  Gets the current time from the RTC.
 * @note   Reads the seconds from the RTC counter and converts it to calendar format.
 * @param  time: [Output] Pointer to a structure that will receive the current time.
 * @return None
 */
void RTC_GetTime(RtcTime_t *time);

#endif /* _RTC_DRV_H_ */
