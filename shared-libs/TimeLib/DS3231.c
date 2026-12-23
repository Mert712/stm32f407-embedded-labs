/*
DS3231.cpp: DS3231 Real-Time Clock library
Eric Ayars
4/1/11

Spliced in DateTime all-at-once reading (to avoid rollover) and unix time
from Jean-Claude Wippler and Limor Fried
Andy Wickert
5/15/11

Fixed problem with SD processors(no function call) by replacing all occurences of the term PM, which
is defined as a macro on SAMD controllers by PM_time.
Simon Gassner
11/28/2017

Fixed setting 12-hour clock in setHour function so that 12:xx AM is not stored as 00:xx and corrected
the setting of the PM flag for 12:xx PM.  These address certain DS3231 errors in properly setting the
AM/PM (bit 5) flag in the 02h register when passing from AM to PM and PM to AM.
David Merrifield
04/14/2020

Changed parameter to uint16_t in isleapYear() because the function performs 16-bit arithmetic
at (y % 400) and because date2days() calls it with a uint16_t parameter. Grouped and typecast certain parameters and intermediate results in the constructor DateTime_DateTime (uint32_t t) to resolve a couple of non-fatal compiler warnings.
David Sparks
08 Sept 2022

Released into the public domain.
*/

#include "DS3231.h"
#include "IOTime.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

// I2C address of the device
const uint8_t DS3231_ADDRESS = 0xD0; // It is 0xB8, we shift one bit to the left

// YEAR
const uint8_t BITS_YEAR = 0xFF;

// MONTH
const uint8_t BITS_MNTH = 0x1F;
const uint8_t BITS_CENT = 0x80;
// MONTH DAY
const uint8_t BITS_MDAY = 0x3F;
// WEEK DAY
const uint8_t BITS_WDAY = 0x07;
//HOUR
const uint8_t DS3231_12H_24HN 	= 0x40;
const uint8_t DS3231_AMN_PM 	= 0x20;
const uint8_t BITS_24HOUR 	= 0x3F;
const uint8_t BITS_12HOUR 	= 0x1F;
// MINUTES
const uint8_t BITS_MINS = 0x7F;
// SECONDS
const uint8_t BITS_SECS = 0x7F;

// Status register bits
const uint8_t DS3231_A1F  		= 0x01; 		// Alarm 1 flag
const uint8_t DS3231_A2F  		= 0x02; 		// Alarm 2 flag
const uint8_t DS3231_BUSY 		= 0x04; 		// BUSY flag
const uint8_t DS3231_EN32kHz	= 0x08; 		// Enable 32kHz oscillator
const uint8_t DS3231_OSF 		= 0x80; 		// OSF Flag
// Control registers
const uint8_t DS3231_A1IE    = 0x01; // Alarm 1 enabled
const uint8_t DS3231_A2IE    = 0x02; // Alarm 2 enabled
const uint8_t DS3231_INTCN   = 0x04; // Interrupt enable
const uint8_t DS3231_RS1 	 = 0x08; // RS1 flag
const uint8_t DS3231_RS2 	 = 0x10; // RS2 flag
const uint8_t DS3231_CONV 	 = 0x20; // CONV flag
const uint8_t DS3231_BBSQW 	 = 0x40; // BBSQW flag
const uint8_t DS3231_EOSC 	 = 0x80; // Not EOSC flag
const uint8_t DS3231_AIEMASK = (DS3231_A1IE | DS3231_A2IE);
const uint8_t DS3231_RSMASK  = (DS3231_RS1 | DS3231_RS2);

// Alarm bits
const uint8_t DS3231_MX = 0x80; // M1,M2,M3,M4 flags
const uint8_t DS3231_DY = 0x40; // DY/notDT (day of week/not day of month)


// Register defines
const uint8_t DS3231_REG_TIMEDATE = 0x00;	// The location of seconds registry

const uint8_t DS3231_REG_WEEKDAY = 0x03;		// The location of week day register
const uint8_t DS3231_REG_DATE_SIZE = 0x04;		// Date size
const uint8_t DS3231_REG_TIME_SIZE = 0x03;		// Time size
const uint8_t DS3231_REG_TIMEDATE_SIZE = 0x07;	// Date time size
const uint8_t DS3231_REG_CONTROL = 0x0E;		// The location of control register
const uint8_t DS3231_REG_STATUS = 0x0F;			// The location of status register
const uint8_t DS3231_REG_AGING     = 0x10;		// The location of aging register
const uint8_t DS3231_REG_TEMP = 0x11;			// The location of temperature registry
const uint8_t DS3231_REG_TEMP_SIZE = 0x02;		// Temperature register size
const uint8_t DS3231_REG_ALARMONE = 0x07;		// The location of temperature re
const uint8_t DS3231_REG_ALARMONE_SIZE = 0x04;	// Temperature register size
const uint8_t DS3231_REG_ALARMTWO = 0x0B;		// The location of temperature re
const uint8_t DS3231_REG_ALARMTWO_SIZE = 0x03;	// Temperature register size

int rtcx_findPosition(uint8_t value)
{
    // Check if n has exactly one set bit
    if (value == 0 || (value & (value - 1)) != 0)
    	return -1;
    value = (uint8_t) (log2(value)+0.1);
    return value; // ensure that the value is not less than integer value
}
void rtcx_constructor(DS3231* ds3231, I2C_HandleTypeDef* hi2c)
{
	ds3231->hi2c = hi2c;
	ds3231->i2caddr = DS3231_ADDRESS;
	ds3231->error = HAL_OK;
}
void rtcx_init(DS3231* ds3231, OLED *oled)
{
	uint64_t compiled = 0;
	// StringToTime(&ds3231->dtm, "Jan 28 2026", "17:50:50", true);
	StringToTime(&ds3231->dtm, __DATE__, __TIME__, true);
	char timeBuffer[21] = "";
	TimeToISOString(timeBuffer, sizeof(timeBuffer), &ds3231->dtm);
	compiled = MakeTime(&ds3231->dtm);
	printf("Compile time %s\n", timeBuffer);
	if (!rtcx_IsDateTimeValid(ds3231))
	{
		if (ds3231->error != HAL_OK)
		{
			// we have a communications error
			// see https://www.arduino.cc/en/Reference/WireEndTransmission for
			// what the number means
			OLED_PrintMessage(oled, true, "RTC comm error %d\n",ds3231->error);
		}
		else
		{
			// Common Causes:
			//    1) first time you ran and the device wasn't running yet
			//    2) the battery on the device is low or even missing
			OLED_PrintMessage(oled, true, "RTC confidence error.\n");
			// following line sets the RTC to the date & time this sketch was compiled
			// it will also reset the valid flag internally unless the Rtc device is
			// having an issue
			rtcx_setDateTime(ds3231);
		}
		display(oled);
		HAL_Delay(2000);
	}
	if (!rtcx_GetIsRunning(ds3231))
	{
		OLED_PrintMessage(oled, true, "Starting RTC now");
		display(oled);
		HAL_Delay(2000);
		rtcx_SetIsRunning(ds3231, true);
	}
	rtcx_enable32kHz(ds3231, false);
	rtcx_SetSquareWavePin(ds3231, false, 0);
	// Set time to the specified time for debug purposes
	// rtcx_setDateTime(ds3231);
	rtcx_getDateTime(ds3231);

	TimeToISOString(timeBuffer, sizeof(timeBuffer), &ds3231->dtm);
	uint64_t now = MakeTime(&ds3231->dtm);
	printf("Current time %s\n", timeBuffer);
	if (now < compiled)
	{
		OLED_PrintMessage(oled, true, "RTC < compiled!\n");
		display(oled);
		HAL_Delay(2000);
		GmtTime(&ds3231->dtm, compiled);
		rtcx_setTime(ds3231);
	}
	else if (now > compiled)
	{
		OLED_PrintMessage(oled, true, "RTC > compiled.\n");
		display(oled);
		HAL_Delay(2000);
	}
	else if (now == compiled)
	{
		OLED_PrintMessage(oled, true, "RTC=Compiled!");
		display(oled);
		HAL_Delay(2000);
	}
	clearDisplay(oled);

	//	ds3231->dtm.second = 45;
	//	rtcx_setDateTime(ds3231);

	// Enable interrupts
	//	rtcx_turnOnAlarm(ds3231, 1);
	//	rtcx_turnOnAlarm(ds3231, 2);

	rtcx_getA1Time(ds3231, true);
	rtcx_getA2Time(ds3231, true);

	// clear fired bits
	rtcx_clearAlarmFired(ds3231, 1); // Clear flag;
	rtcx_clearAlarmFired(ds3231, 2); // Clear flag;
	ds3231->A1Bit.fired = 0;
	ds3231->A2Bit.fired = 0;
	// Set enable bits
	rtcx_isAlarmEnabled(ds3231, 1);
	rtcx_isAlarmEnabled(ds3231, 2);
	// Set the durations
	ds3231->A1Time.duration = 20;
	ds3231->A2Time.duration = 20;
	// Set alarm
	ds3231->aring = ds3231->dtm;
	ds3231->aring.second = 10;
	ds3231->aring.minute++;
	NormalizeDateTime(&ds3231->aring);

	ds3231->A1Bit.dy = 0;
	ds3231->A1Bit.h12 = ds3231->aring.h12;
	ds3231->A1Bit.pm = ds3231->aring.pm;
	if(ds3231->A1Bit.dy)
		ds3231->A1Time.wdate = ds3231->aring.wday;
	else
		ds3231->A1Time.wdate = ds3231->aring.date;

	ds3231->A1Time.second = ds3231->aring.second;
	ds3231->A1Time.minute = ds3231->aring.minute;
	ds3231->A1Time.hour = ds3231->aring.hour;
	rtcx_setA1Time(ds3231);

	ds3231->A2Bit.dy = 0;
	ds3231->A2Bit.h12 = ds3231->aring.h12;
	ds3231->A2Bit.pm = ds3231->aring.pm;
	if(ds3231->A2Bit.dy)
		ds3231->A2Time.wdate = ds3231->aring.wday;
	else
		ds3231->A2Time.wdate = ds3231->aring.date;
	ds3231->A2Time.second = 0;
	ds3231->A2Time.minute = ds3231->aring.minute;
	ds3231->A2Time.hour = ds3231->aring.hour;
	rtcx_setA2Time(ds3231);

}
// Private functions
uint8_t rtcx_getReg(DS3231* ds3231, uint8_t regAddress)
{
	// Read selected control uint8_t
	// first uint8_t (0) is 0x0e, second (1) is 0x0f
	uint8_t tmbuf = 0;
	ds3231->error = HAL_I2C_Mem_Read(ds3231->hi2c, ds3231->i2caddr, regAddress, I2C_MEMADD_SIZE_8BIT, &tmbuf, 1, 1000);
	if(ds3231->error != HAL_OK)
		return 0;
	return tmbuf;
}

void rtcx_setReg(DS3231* ds3231, uint8_t regAddress, uint8_t regValue)
{
	// Write the selected control uint8_t.
	// first uint8_t (0) is 0x0e, second (1) is 0x0f
	ds3231->error = HAL_I2C_Mem_Write(ds3231->hi2c, ds3231->i2caddr, regAddress, I2C_MEMADD_SIZE_8BIT, &regValue, 1, 1000);
}
uint8_t GetAgingOffset(DS3231* ds3231)
{
    return rtcx_getReg(ds3231, DS3231_REG_AGING);
}

void SetAgingOffset(DS3231* ds3231, int8_t value)
{
	rtcx_setReg(ds3231, DS3231_REG_AGING, value);
}
bool rtcx_IsDateTimeValid(DS3231* ds3231)
{
	// Returns false if the oscillator has been off for some reason.
	// If this is the case, the time is probably not correct.
    uint8_t status = rtcx_getReg(ds3231, DS3231_REG_STATUS);
    return (!(status & DS3231_OSF) && (ds3231->error == HAL_OK));
}

bool rtcx_GetIsRunning(DS3231* ds3231)
{
    uint8_t creg = rtcx_getReg(ds3231, DS3231_REG_CONTROL);
    return (!(creg & DS3231_EOSC) && (ds3231->error == HAL_OK));
}
void rtcx_SetIsRunning(DS3231* ds3231, bool isRunning)
{
    uint8_t creg = rtcx_getReg(ds3231, DS3231_REG_CONTROL);
    if (isRunning)
    {
        creg &= ~DS3231_EOSC;
    }
    else
    {
        creg |= DS3231_EOSC;
    }
    rtcx_setReg(ds3231, DS3231_REG_CONTROL, creg);
}

// Read the current time from DS3231
bool rtcx_getDateTime(DS3231 *ds3231)
{
	// This is the first register address (Seconds)
	// We'll read from here on for 7 bytes: secs, minutes, hours, days, months and years.
	ds3231->error = HAL_I2C_Mem_Read(ds3231->hi2c, ds3231->i2caddr, DS3231_REG_TIMEDATE, I2C_MEMADD_SIZE_8BIT, ds3231->dtm.ui8, DS3231_REG_TIMEDATE_SIZE, 1000);
	if(ds3231->error != HAL_OK)
	{
		ds3231->dtm.ui64[0] = 0;
		return false;
	}
	ds3231->dtm.second = BcdToDec(ds3231->dtm.second & BITS_SECS);
	ds3231->dtm.minute = BcdToDec(ds3231->dtm.minute & BITS_MINS);
	ds3231->dtm.h12 = (ds3231->dtm.hour & DS3231_12H_24HN)?1:0;
	if (ds3231->dtm.h12)
	{
		// Get h12 mode time
		ds3231->dtm.pm = (ds3231->dtm.hour & DS3231_AMN_PM)?1:0;
		ds3231->dtm.hour = BcdToDec(ds3231->dtm.hour & BITS_12HOUR) % HOURS_PER_DAY2;
	}
	else
	{
		ds3231->dtm.hour = BcdToDec(ds3231->dtm.hour & BITS_24HOUR);
		ds3231->dtm.pm = 0;
	}
	ds3231->dtm.wday = BcdToDec(ds3231->dtm.wday & BITS_WDAY);
	ds3231->dtm.wday = (ds3231->dtm.wday + DAYS_PER_WEEK - 1)% DAYS_PER_WEEK;
	ds3231->dtm.date = BcdToDec(ds3231->dtm.date & BITS_MDAY);
	ds3231->dtm.cent = (ds3231->dtm.month&BITS_CENT)?1:0;
	ds3231->dtm.month = BcdToDec(ds3231->dtm.month & BITS_MNTH);
	ds3231->dtm.month = (ds3231->dtm.month + MNTH_PER_YEAR - 1) % MNTH_PER_YEAR;
	ds3231->dtm.year = BcdToDec(ds3231->dtm.year & BITS_YEAR) + (ds3231->dtm.cent?100:0);
	return true;
}

// Read the current time from DS3231
bool rtcx_getTime(DS3231 *ds3231)
{
	// This is the first register address (Seconds)
	// We'll read from here on for 7 bytes: secs, minutes, hours, days, months and years.
	ds3231->error = HAL_I2C_Mem_Read(ds3231->hi2c, ds3231->i2caddr, DS3231_REG_TIMEDATE, I2C_MEMADD_SIZE_8BIT, ds3231->dtm.ui8, DS3231_REG_TIME_SIZE, 1000);
	if(ds3231->error != HAL_OK)
	{
		ds3231->dtm.ui64[0] = 0;
		return false;
	}
	ds3231->dtm.second = BcdToDec(ds3231->dtm.second & BITS_SECS);
	ds3231->dtm.minute = BcdToDec(ds3231->dtm.minute & BITS_MINS);
	ds3231->dtm.h12 = (ds3231->dtm.hour & DS3231_12H_24HN)?1:0;
	if (ds3231->dtm.h12)
	{
		// Get h12 mode time
		ds3231->dtm.pm = (ds3231->dtm.hour & DS3231_AMN_PM)?1:0;
		ds3231->dtm.hour = BcdToDec(ds3231->dtm.hour & BITS_12HOUR) % HOURS_PER_DAY2;
	}
	else
	{
		ds3231->dtm.hour = BcdToDec(ds3231->dtm.hour & BITS_24HOUR);
		ds3231->dtm.pm = 0;
	}
	return true;
}

// Read the current time from DS3231
bool rtcx_getDate(DS3231 *ds3231)
{
	// This is the first register address (Seconds)
	// We'll read from here on for 7 bytes: secs, minutes, hours, days, months and years.
	ds3231->error = HAL_I2C_Mem_Read(ds3231->hi2c, ds3231->i2caddr, DS3231_REG_WEEKDAY, I2C_MEMADD_SIZE_8BIT, ds3231->dtm.ui8 + WDAY_BYTE, DS3231_REG_DATE_SIZE, 1000);
	if(ds3231->error != HAL_OK)
	{
		ds3231->dtm.ui64[0] = 0;
		return false;
	}
	ds3231->dtm.wday = BcdToDec(ds3231->dtm.wday & BITS_WDAY);
	ds3231->dtm.wday = (ds3231->dtm.wday + DAYS_PER_WEEK - 1)% DAYS_PER_WEEK;
	ds3231->dtm.date = BcdToDec(ds3231->dtm.date & BITS_MDAY);
	ds3231->dtm.cent = (ds3231->dtm.month&BITS_CENT)?1:0;
	ds3231->dtm.month = BcdToDec(ds3231->dtm.month & BITS_MNTH);
	ds3231->dtm.month = (ds3231->dtm.month + MNTH_PER_YEAR - 1) % MNTH_PER_YEAR;
	ds3231->dtm.year = BcdToDec(ds3231->dtm.year & BITS_YEAR) + (ds3231->dtm.cent?100:0);
	return true;
}
// epoch = UnixTime and starts at 01.01.1970 00:00:00
void rtcx_setDateTime(DS3231* ds3231)
{
	DateTime* tmBuf = &(DateTime){0};
	// If Oscillator was stopped OSF (Oscillator Stop Bit) was set
	// That means the clock was not correct, therefore we need to reset this flag in order to detect errors later.
	tmBuf->ui8[0] = rtcx_getReg(ds3231, DS3231_REG_STATUS);
#ifdef _DEBUG
	if(tmBuf->ui8[0] & DS3231_OSF)
		printf("rtcx_setDateTime: The oscillator was stopped! Reset the OSF flag!\n");
#endif
	rtcx_setReg(ds3231, DS3231_REG_STATUS, (tmBuf->ui8[0] & (~DS3231_OSF)));

	memcpy(tmBuf, &ds3231->dtm, sizeof(DateTime));
	NormalizeDateTime(tmBuf);
	tmBuf->second = DecToBcd(tmBuf->second);
	tmBuf->minute = DecToBcd(tmBuf->minute);
	if(tmBuf->h12)
	{
		tmBuf->hour = DecToBcd(!tmBuf->hour?12:tmBuf->hour)|DS3231_12H_24HN;
		if(tmBuf->pm) tmBuf->hour |= DS3231_AMN_PM;
	}
	else
		tmBuf->hour = DecToBcd(tmBuf->hour);
	tmBuf->wday = DecToBcd(tmBuf->wday + 1);
	tmBuf->date = DecToBcd(tmBuf->date);
	tmBuf->month = DecToBcd((tmBuf->month + 1))|(tmBuf->cent?BITS_CENT:0);
	tmBuf->year = DecToBcd(tmBuf->year);
	ds3231->error = HAL_I2C_Mem_Write(ds3231->hi2c, ds3231->i2caddr, DS3231_REG_TIMEDATE, I2C_MEMADD_SIZE_8BIT , tmBuf->ui8, DS3231_REG_TIMEDATE_SIZE, 1000);
}

void rtcx_setTime(DS3231* ds3231)
{
	// If Oscillator was stopped OSF (Oscillator Stop Bit) was set
	// That means the clock was not correct, therefore we need to reset this flag in order to detect errors later.
	DateTime* tmBuf = &(DateTime){0};
	tmBuf->ui8[0] = rtcx_getReg(ds3231, DS3231_REG_STATUS);
#ifdef _DEBUG
	if(tmBuf->ui8[0] & DS3231_OSF)
		printf("rtcx_setTime: The oscillator was stopped! Reset the OSF flag!\n");
#endif
	rtcx_setReg(ds3231, DS3231_REG_STATUS, (tmBuf->ui8[0] & (~DS3231_OSF)));

	memcpy(tmBuf, &ds3231->dtm, sizeof(DateTime));
	NormalizeDateTime(tmBuf);
	tmBuf->second = DecToBcd(tmBuf->second);
	tmBuf->minute = DecToBcd(tmBuf->minute);
	if(tmBuf->h12)
	{
		tmBuf->hour = DecToBcd(!tmBuf->hour?12:tmBuf->hour)|DS3231_12H_24HN;
		if(tmBuf->pm)
			tmBuf->hour |= DS3231_AMN_PM;
	}
	else
		tmBuf->hour = DecToBcd(tmBuf->hour);
	ds3231->error = HAL_I2C_Mem_Write(ds3231->hi2c, ds3231->i2caddr, DS3231_REG_TIMEDATE, I2C_MEMADD_SIZE_8BIT , tmBuf->ui8, DS3231_REG_TIME_SIZE, 1000);
}
// Sets date
void rtcx_setDate(DS3231* ds3231)
{
	DateTime* tmBuf = &(DateTime){0};
	memcpy(tmBuf, &ds3231->dtm, sizeof(DateTime));
	NormalizeDateTime(tmBuf);
	tmBuf->wday = DecToBcd(tmBuf->wday + 1);
	tmBuf->date = DecToBcd(tmBuf->date);
	tmBuf->month = DecToBcd((tmBuf->month + 1))|(tmBuf->cent?BITS_CENT:0);
	tmBuf->year = DecToBcd(tmBuf->year);
	ds3231->error = HAL_I2C_Mem_Write(ds3231->hi2c, ds3231->i2caddr, DS3231_REG_WEEKDAY, I2C_MEMADD_SIZE_8BIT, tmBuf->ui8 + WDAY_BYTE, DS3231_REG_DATE_SIZE, 1000);
}

void rtcx_forceConversion(DS3231* ds3231)
{
	uint8_t tmpbuf = rtcx_getReg(ds3231, DS3231_REG_STATUS); // Read status register
	if(!(tmpbuf & DS3231_BUSY)) // Is it busy? Conversion has 64 second update cycle
	{
		tmpbuf = rtcx_getReg(ds3231, DS3231_REG_CONTROL); // Read control register.
		rtcx_setReg(ds3231, DS3231_REG_CONTROL, tmpbuf|DS3231_CONV); // Write new value to force the conversion.
	}
}

float rtcx_getTemperature(DS3231* ds3231) {
	// Checks the internal thermometer on the DS3231 and returns the
	// temperature as a floating-point value.
	// Updated / modified a tiny bit from "Coding Badly" and "Tri-Again"
	// http://forum.arduino.cc/index.php/topic,22301.0.html

    // Temperature is represented as a 10-bit code with a resolution
    // of 1/4th °C and is accessable as a signed 16-bit integer at
    // locations 11h and 12h.
    //
    //       |         r11h          | DP |         r12h         |
    // Bit:   15 14 13 12 11 10  9  8   .  7  6  5  4  3  2  1  0  -1 -2
    //         s  i  i  i  i  i  i  i   .  f  f  0  0  0  0  0  0
    //
    // As it takes (8) right-shifts to register the decimal point (DP) to
    // the right of the 0th bit, the overall word scaling equals 256.
    //
    // For example, at +/- 25.25°C, concatenated registers <r11h:r12h> =
    // 256 * (+/- 25+(1/4)) = +/- 6464, or 1940h / E6C0h.

	float temp3231;
	uint8_t tmpbuf[2] = {0};
	ds3231->error = HAL_I2C_Mem_Read(ds3231->hi2c, ds3231->i2caddr, DS3231_REG_TEMP, I2C_MEMADD_SIZE_8BIT, tmpbuf, DS3231_REG_TEMP_SIZE, 1000);
	if(ds3231->error == HAL_OK)
	  temp3231 = (int8_t)tmpbuf[0] + (tmpbuf[1]>>6)/4.0f;
	else
	  temp3231 = -9999.0;
	return temp3231;
}


void rtcx_getA1Time(DS3231* ds3231, bool bClearFlags)
{
	if(bClearFlags)
	    ds3231->A1Bit.ui8[0] = 0x0;
	HAL_I2C_Mem_Read(ds3231->hi2c, ds3231->i2caddr, DS3231_REG_ALARMONE, I2C_MEMADD_SIZE_8BIT, ds3231->A1Time.ui8, DS3231_REG_ALARMONE_SIZE, 1000);
	// Read alarm bits first
	// put A1M1 bit in position 0 of DS3231_AlarmBits.
	ds3231->A1Bit.m1 = (ds3231->A1Time.second & DS3231_MX)?1:0;
	// put A1M2 bit in position 1 of DS3231_AlarmBits.
	ds3231->A1Bit.m2 = (ds3231->A1Time.minute & DS3231_MX)?1:0;
	// put A1M3 bit in position 2 of DS3231_AlarmBits.
	ds3231->A1Bit.m3 = (ds3231->A1Time.hour & DS3231_MX)?1:0;
	// put A1M4 bit in position 3 of DS3231_AlarmBits.
	ds3231->A1Bit.m4 = (ds3231->A1Time.wdate & DS3231_MX)?1:0;
	// determine A1 12/24 mode
	ds3231->A1Bit.h12 = (ds3231->A1Time.hour & DS3231_12H_24HN)?1:0;
	if(ds3231->A1Bit.h12)
		ds3231->A1Bit.pm = (ds3231->A1Time.hour & DS3231_AMN_PM)?1:0; // Valid only 12h format
	else
		ds3231->A1Bit.pm = 0;
	ds3231->A1Bit.dy = (ds3231->A1Time.wdate & DS3231_DY)?1:0;  // week or month day
	// This would set the enable flag inside function
	rtcx_isAlarmEnabled(ds3231, 1);
	// Convert BCD second to decimal
	ds3231->A1Time.second = BcdToDec(ds3231->A1Time.second & BITS_SECS);
	// Convert BCD second to decimal
	ds3231->A1Time.minute	= BcdToDec(ds3231->A1Time.minute & BITS_MINS);
	// determine A1 12/24 mode
	ds3231->A1Time.hour	= BcdToDec(ds3231->A1Time.hour & (ds3231->A1Bit.h12?BITS_12HOUR:BITS_24HOUR));	// 12-hour
	if(ds3231->A1Bit.h12)
		ds3231->A1Time.hour = ds3231->A1Time.hour % HOURS_PER_DAY2;
	if(ds3231->A1Bit.dy)
		ds3231->A1Time.wdate = (BcdToDec(ds3231->A1Time.wdate & BITS_WDAY) + DAYS_PER_WEEK - 1)%DAYS_PER_WEEK; // week or month date
	else
		ds3231->A1Time.wdate	= BcdToDec(ds3231->A1Time.wdate & BITS_MDAY);
}

void rtcx_getA2Time(DS3231* ds3231, bool bClearFlags)
{
	if(bClearFlags)
	    ds3231->A2Bit.ui8[0] = 0x0;
	HAL_I2C_Mem_Read(ds3231->hi2c, ds3231->i2caddr, DS3231_REG_ALARMTWO, I2C_MEMADD_SIZE_8BIT, &ds3231->A2Time.ui8[1], DS3231_REG_ALARMTWO_SIZE, 1000);

	// Read alarm bits first
	ds3231->A2Bit.m2 = 0;
	// Only on zero second
	ds3231->A2Time.second = 0;
	// put A2M2 bit in position 1 of DS3231_AlarmBits.
	ds3231->A2Bit.m2 = (ds3231->A2Time.minute & DS3231_MX)?1:0;
	// put A2M3 bit in position 2 of DS3231_AlarmBits.
	ds3231->A2Bit.m3 = (ds3231->A2Time.hour & DS3231_MX)?1:0;
	// put A2M4 bit in position 3 of DS3231_AlarmBits.
	ds3231->A2Bit.m4 = (ds3231->A2Time.wdate & DS3231_MX)?1:0;
	// determine A2 12/24 mode
	ds3231->A2Bit.h12 = (ds3231->A2Time.hour & DS3231_12H_24HN)?1:0;
	if(ds3231->A2Bit.h12)
		ds3231->A2Bit.pm = (ds3231->A2Time.hour & DS3231_AMN_PM)?1:0; // Valid only 12h format
	else
		ds3231->A2Bit.pm = 0;
	ds3231->A2Bit.dy = (ds3231->A2Time.wdate & DS3231_DY)?1:0;  // week or month day
	// This would set the enable flag inside function
	rtcx_isAlarmEnabled(ds3231, 2);
	// Convert BCD second to decimal
	ds3231->A2Time.minute	= BcdToDec(ds3231->A2Time.minute & BITS_MINS);
	// determine A1 12/24 mode
	ds3231->A2Time.hour	= BcdToDec(ds3231->A2Time.hour & (ds3231->A2Bit.h12?BITS_12HOUR:BITS_24HOUR));	// 12-hour
	if(ds3231->A2Bit.h12)
		ds3231->A2Time.hour = ds3231->A2Time.hour % HOURS_PER_DAY2;
	if(ds3231->A2Bit.dy)
		ds3231->A2Time.wdate	= (BcdToDec(ds3231->A2Time.wdate & BITS_WDAY) + DAYS_PER_WEEK - 1)%DAYS_PER_WEEK; // week or month date
	else
		ds3231->A2Time.wdate	= BcdToDec(ds3231->A2Time.wdate & BITS_MDAY);		// week or month date
}

void rtcx_setA1Time(DS3231* ds3231)
{
	//	Sets the alarm-1 date and time on the DS3231, using A1* information
	uint8_t tmpbuf[DS3231_REG_ALARMONE_SIZE];
	// Send A1 second and A1M1
	tmpbuf[0] = DecToBcd(ds3231->A1Time.second) | ((ds3231->A1Bit.m1)?DS3231_MX:0);
	// Send A1 Minute and A1M2
	tmpbuf[1] = DecToBcd(ds3231->A1Time.minute) | ((ds3231->A1Bit.m2)?DS3231_MX:0);
	// Figure out A1 hour
	if (ds3231->A1Bit.h12) {
		// Start by converting existing time to h12 if it was given in 24h.
		if (ds3231->A1Time.hour >= HOURS_PER_DAY2)
		{
			// Do not change date in this case
			if((ds3231->A1Time.hour/HOURS_PER_DAY2)%2)
				ds3231->A1Bit.pm = !ds3231->A1Bit.pm;
			ds3231->A1Time.hour %= HOURS_PER_DAY2;
		}
		// Convert the hour to BCD and add appropriate flags.
		tmpbuf[2] = DecToBcd(!ds3231->A1Time.hour?HOURS_PER_DAY2:ds3231->A1Time.hour) | (ds3231->A1Bit.pm?DS3231_AMN_PM:0) | DS3231_12H_24HN;
	} else // Now for 24h
		tmpbuf[2] = DecToBcd(ds3231->A1Time.hour);
	tmpbuf[2] |=  ((ds3231->A1Bit.m3)?DS3231_MX:0);
	// Figure out A1 date/date and A1M4
	tmpbuf[3] = ((ds3231->A1Bit.m4)?DS3231_MX:0);

	// Set A1 Day/Date flag (Otherwise it's zero)
	if (ds3231->A1Bit.dy)
		tmpbuf[3] |= DS3231_DY | (DecToBcd((ds3231->A1Time.wdate % DAYS_PER_WEEK) + 1) & BITS_WDAY);
	else
		tmpbuf[3] |= (DecToBcd(ds3231->A1Time.wdate) & BITS_MDAY);
	ds3231->error = HAL_I2C_Mem_Write(ds3231->hi2c, ds3231->i2caddr, DS3231_REG_ALARMONE, I2C_MEMADD_SIZE_8BIT, tmpbuf, DS3231_REG_ALARMONE_SIZE, 1000);
}

void rtcx_setA2Time(DS3231* ds3231) {
	//	Sets the alarm-1 date and time on the DS3231, using A1* information
	uint8_t tmpbuf[DS3231_REG_ALARMTWO_SIZE];
	// Send A2 Minute and A2M2
	tmpbuf[0] = DecToBcd(ds3231->A2Time.minute) | ((ds3231->A2Bit.m2)?DS3231_MX:0);
	// Figure out A2 hour
	if (ds3231->A2Bit.h12) {
		// Start by converting existing time to h12 if it was given in 24h.
		if (ds3231->A2Time.hour >= HOURS_PER_DAY2)
		{
			// Do not change date in this case
			// well, then, this obviously isn't a h12 time, is it?
			if((ds3231->A2Time.hour/HOURS_PER_DAY2)%2)
				ds3231->A2Bit.pm = !ds3231->A2Bit.pm;
			ds3231->A2Time.hour %= HOURS_PER_DAY2;
		}
		// Convert the hour to BCD and add appropriate flags.
		tmpbuf[1] = DecToBcd(!ds3231->A2Time.hour?HOURS_PER_DAY2:ds3231->A2Time.hour) | (ds3231->A1Bit.pm?DS3231_AMN_PM:0) | DS3231_12H_24HN;
	} else {
		// Now for 24h
		tmpbuf[1] = DecToBcd(ds3231->A2Time.hour);
	}
	tmpbuf[1] = tmpbuf[1] | ((ds3231->A2Bit.m3)?DS3231_MX:0);
	// Figure out A2 date/date and A2M4
	tmpbuf[2] = ((ds3231->A2Bit.m4)?DS3231_MX:0);
	if (ds3231->A2Bit.dy)
	{
		// Set A2 Day/Date flag (Otherwise it's zero)
		tmpbuf[2] |= DS3231_DY | (DecToBcd((ds3231->A2Time.wdate % DAYS_PER_WEEK) + 1) & BITS_WDAY);
	}else
		tmpbuf[2] |= (DecToBcd(ds3231->A1Time.wdate) & BITS_MDAY);
	ds3231->error = HAL_I2C_Mem_Write(ds3231->hi2c, ds3231->i2caddr, DS3231_REG_ALARMTWO, I2C_MEMADD_SIZE_8BIT, tmpbuf, DS3231_REG_ALARMTWO_SIZE, 1000);
}

void rtcx_setAlarmEnable(DS3231* ds3231,uint8_t Alarm) {
	// turns off alarm number "Alarm". Defaults to 2 if Alarm is not 1.
	// Leaves interrupt pin alone.
	uint8_t tmpbuf = rtcx_getReg(ds3231, DS3231_REG_CONTROL);
	if(Alarm == 1)
	{
		if(ds3231->A1Bit.en)
				tmpbuf |= DS3231_A1IE;
		else
				tmpbuf &= ~DS3231_A1IE;
	}
	else
	{
		if(ds3231->A2Bit.en)
				tmpbuf |= DS3231_A2IE;
		else
				tmpbuf &= ~DS3231_A2IE;
	}
	rtcx_setReg(ds3231, DS3231_REG_CONTROL, tmpbuf);
}

bool rtcx_isAlarmEnabled(DS3231* ds3231, uint8_t Alarm)
{
	// Checks whether the given alarm is enabled.
	if (Alarm == 1)
	{
		ds3231->A1Bit.en = (rtcx_getReg(ds3231, DS3231_REG_CONTROL) & DS3231_A1IE)?1:0;
		return ds3231->A1Bit.en;
	}
	ds3231->A2Bit.en = (rtcx_getReg(ds3231, DS3231_REG_CONTROL) & DS3231_A2IE)?1:0;
	return ds3231->A2Bit.en;
}

bool rtcx_isAlarmFired(DS3231* ds3231,uint8_t Alarm) {
	uint8_t tmpbuf = rtcx_getReg(ds3231, DS3231_REG_STATUS);
	if(Alarm == 1)
		tmpbuf = (tmpbuf&DS3231_A1F) != 0;
	else
		tmpbuf = (tmpbuf&DS3231_A2F) != 0;
	return tmpbuf;
}

void rtcx_clearAlarmFired(DS3231* ds3231,uint8_t Alarm) {
	// Checks whether alarm 1 or alarm 2 flag is on, returns T/F accordingly.
	// Clears flag, if clear flag is set
	// Defaults to checking alarm 2, unless Alarm == 1.
	uint8_t tmpbuf = rtcx_getReg(ds3231, DS3231_REG_STATUS);
	// Did alarm 1 go off?
	if(Alarm == 1)
		tmpbuf &= ~DS3231_A1F;
	else
		tmpbuf &= ~DS3231_A2F;
	rtcx_setReg(ds3231, DS3231_REG_STATUS, tmpbuf);
}

void rtcx_enableInterrupt(DS3231* ds3231, bool enable)
{
	uint8_t tmpbuf = rtcx_getReg(ds3231, DS3231_REG_CONTROL);
	if (enable)
		tmpbuf |= DS3231_INTCN;
	else
		tmpbuf &= ~DS3231_INTCN;
	rtcx_setReg(ds3231, DS3231_REG_CONTROL, tmpbuf);
}

bool rtcx_isInterruptEnabled(DS3231* ds3231)
{
	bool result = (rtcx_getReg(ds3231, DS3231_REG_STATUS)&DS3231_INTCN)?true:false;
	return result;
}

void rtcx_SetSquareWavePin(DS3231* ds3231, bool battery, uint8_t frequency)
{
	// turns oscillator on or off. True is on, false is off.
	// if battery is true, turns on even for battery-only operation,
	// otherwise turns off if Vcc is off.
	// frequency must be 0, 1, 2, or 3.
	// 0 = 1 Hz
	// 1 = 1.024 kHz
	// 2 = 4.096 kHz
	// 3 = 8.192 kHz (Default if frequency uint8_t is out of range)
	if (frequency > 3)
		frequency = 3;
	// read control uint8_t in, but zero out current state of RS2 and RS1.
	uint8_t tmpbuf = rtcx_getReg(ds3231, DS3231_REG_CONTROL) & ~(DS3231_RS1|DS3231_RS2);
	if (battery) {
		// turn on BBSQW flag
		tmpbuf = tmpbuf | DS3231_BBSQW;
	} else {
		// turn off BBSQW flag
		tmpbuf = tmpbuf & ~DS3231_BBSQW;
	}
	// shift frequency into bits 3 and 4 and set.
	frequency <<= rtcx_findPosition(DS3231_RS1);
	tmpbuf = tmpbuf | frequency;
	// And write the control bits
	rtcx_setReg(ds3231, DS3231_REG_CONTROL, tmpbuf);
}

bool rtcx_enable32kHz(DS3231* ds3231,bool enable) {
	// turn 32kHz pin on or off
	uint8_t tmpbuf = rtcx_getReg(ds3231, DS3231_REG_STATUS);
	bool bRet = (tmpbuf&DS3231_EN32kHz);
	if (enable) {
		// turn on 32kHz pin
		tmpbuf |= DS3231_EN32kHz;
	} else {
		// turn off 32kHz pin
		tmpbuf &= ~DS3231_EN32kHz;
	}
	rtcx_setReg(ds3231, DS3231_REG_STATUS, tmpbuf);
	return bRet;
}

void rtcx_displayTime(OLED* oled, DateTime *dtm, uint8_t blinkDigit)
{
	if(blinkDigit==0){swapTextBGColor(oled);}
	OLED_PrintMessage(oled, false, "%02hu",dtm->hour+(!dtm->hour&&dtm->h12?12:0));
	if(blinkDigit==0){swapTextBGColor(oled);}
	printText(oled, ":");
	if(blinkDigit==1){swapTextBGColor(oled);}
	OLED_PrintMessage(oled, false, "%02hu",dtm->minute);
	if(blinkDigit==1){swapTextBGColor(oled);}
	printText(oled, ":");
	if(blinkDigit==2){swapTextBGColor(oled);}
	OLED_PrintMessage(oled, false, "%02hu",dtm->second);
	if(blinkDigit==2){swapTextBGColor(oled);}
	if(dtm->h12)
	{
		printText(oled, " ");
		printText(oled, dtm->pm?"PM":"AM");
	}
	printText(oled, "\n");

	if(blinkDigit==4){swapTextBGColor(oled);}
	OLED_PrintMessage(oled, false, "%02hu",dtm->year);
	if(blinkDigit==4){swapTextBGColor(oled);}
	printText(oled, "/");
	if(blinkDigit==5){swapTextBGColor(oled);}
	OLED_PrintMessage(oled, false, "%02hu",dtm->month+1);
	if(blinkDigit==5){swapTextBGColor(oled);}
	printText(oled, "/");
	if(blinkDigit==6){swapTextBGColor(oled);}
	OLED_PrintMessage(oled, false, "%02hu",dtm->date);
	if(blinkDigit==6){swapTextBGColor(oled);}
	printText(oled, "\n");
	OLED_PrintMessage(oled, false, "%s ", week_days[dtm->wday]);
	if(blinkDigit==3){swapTextBGColor(oled);}
	printText(oled, dtm->h12?"12H":"24H");
	if(blinkDigit==3){swapTextBGColor(oled);}
}
void rtcx_displayAlarm(OLED* oled, AlarmTime *atm, AlarmBit *abit, uint8_t blinkDigit)
{
	if(blinkDigit==0){swapTextBGColor(oled);}
	OLED_PrintMessage(oled, false, "%02hu",atm->hour+(!atm->hour&&abit->h12?12:0));
	if(blinkDigit==0){swapTextBGColor(oled);}
	printText(oled, ":");

	if(blinkDigit==1){swapTextBGColor(oled);}
	OLED_PrintMessage(oled, false, "%02hu",atm->minute);
	if(blinkDigit==1){swapTextBGColor(oled);}
	printText(oled, ":");

	if(blinkDigit==2){swapTextBGColor(oled);}
	OLED_PrintMessage(oled, false, "%02hu",atm->second);
	if(blinkDigit==2){swapTextBGColor(oled);}

	printText(oled, "\n");
	if(abit->h12)
	{
		OLED_PrintMessage(oled, false, "%s", abit->pm ?"PM":"AM");
		printText(oled, " ");
	}

	printText(oled, abit->h12?"12H":"24H");
	OLED_PrintMessage(oled, false, " ");

	if(blinkDigit==3){swapTextBGColor(oled);}
	if(abit->dy)
		OLED_PrintMessage(oled, false, "%s",week_days[atm->wdate%DAYS_PER_WEEK]);
	else
		OLED_PrintMessage(oled, false, "%02hu",atm->wdate);
	if(blinkDigit==3){swapTextBGColor(oled);}

	OLED_PrintMessage(oled, false, "\n");
	if(blinkDigit==4){swapTextBGColor(oled);}
	OLED_PrintMessage(oled, false, "%s",abit->en?"EN":"DS");
	if(blinkDigit==4){swapTextBGColor(oled);}
	printText(oled, " ");

	if(blinkDigit==5){swapTextBGColor(oled);}
	OLED_PrintMessage(oled, false, "%s",abit->dy?"WDAY":"DATE");
	if(blinkDigit==5){swapTextBGColor(oled);}

	printText(oled, " ");
	if(blinkDigit==6){swapTextBGColor(oled);}
	OLED_PrintMessage(oled, false, "%u",atm->duration);
	if(blinkDigit==6){swapTextBGColor(oled);}
}
