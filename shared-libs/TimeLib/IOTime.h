/*
  CTime.h - STM32 Library for using the time stored in a uint8_t array.

  Ibrahim Onaran <onaran@gmail.com>
  February 2024
*/

#ifndef CTime_h
#define CTime_h
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <time.h>
#include <inttypes.h>
#define SECONDS_FROM_1970_TO_2000 946684800
#define SECS_BYTE 0	//!< Seconds uint8_t position
#define MINS_BYTE 1	//!< Minute uint8_t position
#define HOUR_BYTE 2	//!< Hour uint8_t position [0-23] Always use 24 bit hour
#define WDAY_BYTE 3	//!< Day of week uint8_t position [0-6]
#define MDAY_BYTE 4	//!< Day uint8_t position [1-31]
#define MNTH_BYTE 5	//!< Month uint8_t position [0-11]
#define YEAR_BYTE 6	//!< Year uint8_t position
#define NOOF_BYTE 7 //!< Number of bytes
union DateTimeU
{
	struct{
		uint8_t second; 	// x   s  s    s s s s s 0-59
		uint8_t minute;  	// x   m  m    m m m m m 0-59
		uint8_t hour;  		// x 12h  PM/h h h h h h 12,1-11 pm/am, 0-11 software; 0-23 24h
		uint8_t wday;		// x   x  x    x x w w w 1-7 RTC, 0-6 software
		uint8_t date;		// x   x  x    d d d d d 1-31
		uint8_t month;		// c   m  m    m m m m m 1-12 RTC, 0-11 software, c: century
		uint8_t year;		// y   y  y    y y y y y
		uint8_t h12:1;		// 12h flag
		uint8_t pm:1;		// pm flag
		uint8_t cent:2;		// century flag, 0-1-2-3 resets every 400 years.
		uint8_t reserved:4;	// reserved
	};
	uint8_t ui8[8];
	uint64_t ui64[1];
};
typedef union DateTimeU DateTime;
#define SECS_PER_DAYS 86400U
#define DAYS_PER_YEAR 365U
#define DAYS_PER_WEEK 7U
#define HOURS_PER_DAY 24U
#define HOURS_PER_DAY2 12U
#define SECS_PER_HOUR 3600U
#define SECS_PER_MINS 60U
#define MINS_PER_HOUR 60U
#define DAYS_PER_4YEARS 1461U
#define MNTH_PER_YEAR 12U


#define JANUARY 0
#define FEBRUARY 1
#define MARCH 2
#define APRIL 3
#define MAY 4
#define JUNE 5
#define JULY 6
#define AUGUST 7
#define SEPTEMBER 8
#define OCTOBER 9
#define NOVEMBER 10
#define DECEMBER 11

#define SUN_RISE_HOUR 0
#define SUN_RISE_MINS 1
#define SUN_SET_HOUR 2
#define SUN_SET_MINS 3
#define SUN_OUT_BYTES 4
extern const char* week_days[];
// Source may be NULL, at that case dateTime is reversed to itself.
// void ArrayReverse(uint8_t* dateTime, uint8_t* source, uint8_t sz);
int DayOfWeek(int year, uint8_t month, uint8_t mday);
/**
	* @brief Compares two dates, assuming they are in the same century.
	* @param leftTime The left date-time bytes
	* @param rightTime The right date-time bytes
	* @return (leftDate > rightDate) - (leftDate < rightDate)
*/
int CompareDateTime(DateTime* ltime, DateTime* rtime);
/// <summary>
/// Subtract dates and give the result in seconds
/// </summary>
/// <param name="sign">Sign of result</param>
/// <param name="leftTime">The left operand</param>
/// <param name="rightTime">The right operand</param>
/// <returns>The difference in seconds</returns>
uint64_t SubtructDateTime(int* sign, DateTime* leftTime, DateTime* rightTime);
/**
	* @brief Get date/time 24hr format
	* @param tmCurrent [0-7] {Year(0-99), month(0-11), month day(1-31), week day(0-6), hour(0-23), minute(0-59), seconds(0-59)}
	* @return the time that the second is received in micro seconds
*/
void StringToTime(DateTime* dateTime, const char* date, const char* time, bool h12);
/**
	* @brief Compute DateTime of a given greenwich mean time in seconds till 1970
	* @param DateTime The date time structure to fill
	* @param time The time in seconds since 1970-01-01 00:00:00 UTC
	* @return FALSE in case an error condition, otherwise true
*/
bool GmtTime(DateTime* dateTime, uint64_t time);
uint64_t MakeTime(DateTime* dateTime);

/**
	* @brief See https://man7.org/linux/man-pages/man3/strptime.3.html
	* @param stime Time string
	* @param format Time format
*/
int IsoStringToBytes(const char* stime, char** remain, DateTime* dateTime);
int TimeToISOString(char* timeBuffer, size_t timeBufferLength, DateTime* dateTime);
uint8_t GetMonthDays(uint8_t mnth, uint8_t year);
void NormalizeDateTime(DateTime* dateTime);
/**
	* @brief Convert normal decimal numbers to binary coded decimal:
	* @param val Decimal value
	* @return Binary coded value
*/
uint8_t DecToBcd(uint8_t val);
/**
	* @brief Convert binary coded decimal to normal decimal numbers:
	* @param val Binary coded value
	* @return Decimal value
*/
uint8_t BcdToDec(uint8_t val);
void CalculateSunBoth(int* output, double longitude, double latitude, DateTime* dateTime, int localOffset);
void DateTimeToTm(struct tm* tmStruct, DateTime* dateTime);
#endif
