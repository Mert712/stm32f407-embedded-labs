/*
 * DS3231.h
 *
 * STM32 Library for the DS3231 Real-Time Clock chip
 *
 * (c) Ibrahim Onaran
 * February 2024
 * released into the public domain. 
 * e-mail : onaran@gmail.com
 *
 */

#ifndef DS3231_h
#define DS3231_h
// Main header file would add necessary header file for the current MCU.
#include <time.h>
#include "main.h"  
#include "IOTime.h"
#include "OledLib/IO_SSD1306.h"




/* Retrieves everything you could want to know about alarm
 * one.
 * A1Dy true makes the alarm go on A1Day = Day of Week,
 * A1Dy false makes the alarm go on A1Day = Date of month.
 *
 * uint8_t AlarmBits sets the behavior of the alarms:
 *	Dy	A1M4	A1M3	A1M2	A1M1	Rate
 *	X	1		1		1		1		Once per second
 *	X	1		1		1		0		Alarm when seconds match
 *	X	1		1		0		0		Alarm when min, sec match
 *	X	1		0		0		0		Alarm when hour, min, sec match
 *	0	0		0		0		0		Alarm when date, h, m, s match
 *	1	0		0		0		0		Alarm when DoW, h, m, s match
 *
 *	Dy	A2M4	A2M3	A2M2	Rate
 *	X	1		1		1		Once per minute (at seconds = 00)
 *	X	1		1		0		Alarm when minutes match
 *	X	1		0		0		Alarm when hours and minutes match
 *	0	0		0		0		Alarm when date, hour, min match
 *	1	0		0		0		Alarm when DoW, hour, min match
 *
 *	Note: byte AlarmBits is not explicitly cleared for the getAXTime methods to
 *	support sequential retreival of both alarms with the same byte AlarmBits.
 *	Use the flag bool clearAlarmBits=True to explicitly clear byte AlarmBits on
 *  call to getAXTime.
 */
union AlarmBitU
{
	struct{
		uint8_t m1:1;
		uint8_t m2:1;
		uint8_t m3:1;
		uint8_t m4:1;
		uint8_t dy:1;  		// month or week day
		uint8_t pm:1;  		// pm/am  1/0
		uint8_t h12:1; 		// 12/24 hour 1/0
		uint8_t en:1;  		// Enabled
		uint8_t fired:1;  	// Fired
		uint8_t reserved:7;  	// Fired
	};
	uint8_t ui8[2];
};
typedef union AlarmBitU AlarmBit;

union AlarmTimeU
{
	struct{
		uint8_t second; 	// 12/24 hour 1/0
		uint8_t minute;  	// pm/am  1/0
		uint8_t hour;  		// Hour 0-11 h12, 0-23 h24
		uint8_t wdate;		// week/month day the value in the register
		uint32_t duration;
	};
	uint64_t ui64[1]; // Make it pointer
	uint32_t ui32[2]; // Make it pointer
	uint16_t ui16[4];
	uint8_t  ui8[8];
};
typedef union AlarmTimeU AlarmTime;

// The DS3231 timer handler.
struct DS3231s
{
	// Device related variables
	I2C_HandleTypeDef* hi2c;
	HAL_StatusTypeDef error;
	uint8_t i2caddr; 	// = 0xD0;
	AlarmBit A1Bit;		// AlarmA bits
	AlarmBit A2Bit;		// AlarmB bits
	DateTime dtm;		// Temporary buffer for date and time
	AlarmTime A1Time;	// Alarm1 time
	AlarmTime A2Time;	// Alarm2 time
	DateTime  aring;	// Alarm1 ring time
	DateTime  bring;	// Alarm2 ring time
};
typedef struct DS3231s DS3231;

//Constructor
void rtcx_constructor(DS3231* ds3231, I2C_HandleTypeDef* hi2c);
void rtcx_init(DS3231* ds3231, OLED *oled);
void rtcx_enableInterrupt(DS3231* ds3231, bool enable);
bool rtcx_isInterruptEnabled(DS3231* ds3231);
// Time-retrieval function, stores current time to dtm field
// Returns true if succeeded, false otherwise
bool rtcx_getDateTime(DS3231* ds3231);
bool rtcx_getTime(DS3231 *ds3231);
bool rtcx_getDate(DS3231 *ds3231);
extern const uint8_t DS3231_REG_STATUS;
extern const uint8_t DS3231_REG_CONTROL;

// Time-setting functions
// Note that none of these check for sensibility: You can set the
// date to July 42nd and strange things will probably result.

// set epoch function gives the epoch as parameter and feeds the RTC
// epoch = UnixTime and starts at 01.01.1970 00:00:00
void rtcx_setEpoch(DS3231* ds3231,uint32_t epoch);
void rtcx_setDateTime(DS3231* ds3231);
void rtcx_setTime(DS3231* ds3231);

// Set date
void rtcx_setDate(DS3231* ds3231);


// Temperature function
float rtcx_getTemperature(DS3231* ds3231);
// Conversion has 64 second update cycle, this force conversion between this cycles.
// Wait at least 2 ms before reading temperature.
void rtcx_forceConversion(DS3231* ds3231);

// Alarm functions

// Get Alarm1
void rtcx_getA1Time(DS3231* ds3231, bool bClearFlags);
// Same as rtcx_getA1Time(), but A2 only goes on seconds == 00.
void rtcx_getA2Time(DS3231* ds3231, bool bClearFlags);
// Same as rtcx_getA1Time(), but A2 only goes on seconds == 00.
void rtcx_setA1Time(DS3231* ds3231);
// Set the details for Alarm 1
void rtcx_setA2Time(DS3231* ds3231);
// Enables alarm 1 or 2 and the external interrupt pin.
// If Alarm != 1, it assumes Alarm == 2.
void rtcx_setAlarmEnable(DS3231* ds3231,uint8_t Alarm);
// Disables alarm 1 or 2 (default is 2 if Alarm != 1);
// and leaves the interrupt pin alone.
bool rtcx_isAlarmEnabled(DS3231* ds3231,uint8_t Alarm);
bool rtcx_isAlarmFired(DS3231* ds3231,uint8_t Alarm);
void rtcx_clearAlarmFired(DS3231* ds3231,uint8_t Alarm);

// Oscillator functions
void rtcx_SetSquareWavePin(DS3231* ds3231, bool battery, uint8_t frequency);
// if battery is true, turns on even for battery-only operation,
// otherwise turns off if Vcc is off.
// frequency must be 0, 1, 2, or 3.
// 0 = 1 Hz
// 1 = 1.024 kHz
// 2 = 4.096 kHz
// 3 = 8.192 kHz (Default if frequency uint8_t is out of range);
bool rtcx_enable32kHz(DS3231* ds3231,bool enable);
// Turns the 32kHz output pin on (true); or off (false).
bool rtcx_IsDateTimeValid(DS3231* ds3231);;
// Checks the status of the OSF (Oscillator Stop Flag);.
// If this returns false, then the clock is probably not
// giving you the correct time.
// The OSF is cleared by function setSecond();.
bool rtcx_GetIsRunning(DS3231* ds3231);
void rtcx_SetIsRunning(DS3231* ds3231, bool isRunning);

void rtcx_displayTime(OLED* oled, DateTime *dtm, uint8_t blinkDigit);
void rtcx_displayDate(OLED* oled, DateTime *dtm, uint8_t blinkDigit);
void rtcx_displayAlarm(OLED* oled, AlarmTime *atm, AlarmBit *abit, uint8_t blinkDigit);

uint8_t rtcx_getReg(DS3231* ds3231, uint8_t regAddress);
#endif
