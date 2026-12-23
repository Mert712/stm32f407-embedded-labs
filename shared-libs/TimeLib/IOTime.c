#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdlib.h>

#include "IOTime.h"
const int month_days_sum[] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, DAYS_PER_YEAR };
const char* week_days[] = {"MON", "TUE", "WED", "THU", "FRI", "SAT","SUN"};
#define m_offset 2000
#define SUNDAY_INDEX 6
uint8_t DecToBcd(uint8_t val)
{
	// return (uint8_t)(((val / 10) << 4) + (val % 10));
	return val + 6 * (val / 10);
}
uint8_t BcdToDec(uint8_t val)
{
	return val - 6 * (val >> 4);
	// return (uint8_t)(((val >> 4) * 10) + (val & 0x0F));
}

bool is_leap_year(int year)
{
	return (!(year & 3)) && ((year % 100) || (!(year % 400)));
}

void StringToTime(DateTime* dateTime, const char* date, const char* time, bool is12h)
{
	// sample input: date = "Dec 06 2009",
	// time = "12:34:56" or "12:34:56 AM" "12:34:56 PM"
	long year = strtol(date + 7, NULL, 10);
	dateTime->year = (uint8_t)(year % 100);
	dateTime->cent = ((year) / 100) % 4;
	// Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec
	switch (date[0])
	{
	case 'J':
		if (date[1] == 'a')
			dateTime->month = 0;
		else if (date[2] == 'n')
			dateTime->month = 5;
		else
			dateTime->month = 6;
		break;
	case 'F':
		dateTime->month = 1;
		break;
	case 'A':
		dateTime->month = date[1] == 'p' ? 3 : 7;
		break;
	case 'M':
		dateTime->month = date[2] == 'r' ? 2 : 4;
		break;
	case 'S':
		dateTime->month = 8;
		break;
	case 'O':
		dateTime->month = 9;
		break;
	case 'N':
		dateTime->month = 10;
		break;
	case 'D':
		dateTime->month = 11;
		break;
	}
	dateTime->date = (uint8_t)strtol(date + 4, NULL, 10);
	dateTime->hour = (uint8_t)strtol(time, NULL, 10);
	dateTime->h12 = (time[8] == ' ');
	if (dateTime->h12)
	{
		dateTime->pm = (0x20 | time[9]) == 'p'; // Make it lower case and compare
		dateTime->hour %= HOURS_PER_DAY2;
		if(!is12h)
		{
			if(dateTime->pm)
				dateTime->hour += HOURS_PER_DAY2;
			dateTime->h12 = 0;
			dateTime->pm = 0;
		}
	}
	else if(is12h)
	{
		dateTime->h12 = 1;
		dateTime->pm = dateTime->hour >= HOURS_PER_DAY2;
		dateTime->hour %= HOURS_PER_DAY2;
	}
	dateTime->minute = (uint8_t)strtol(time + 3, NULL, 10);
	dateTime->second = (uint8_t)strtol(time + 6, NULL, 10);
	NormalizeDateTime(dateTime);
}



int DayOfWeek(int year, uint8_t month, uint8_t mday)
{
	static uint8_t t[] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
	year -= (month < 2);
	return (uint8_t)(((year + year / 4 - year / 100 + year / 400 + t[month] + mday + SUNDAY_INDEX) % DAYS_PER_WEEK));
}

uint8_t GetMonthDays(uint8_t mnth, uint8_t year)
{
	switch (mnth % 12)
	{
		// Jan, Mar, May, Jul, Aug, Oct, Dec
	case 0:
	case 2:
	case 4:
	case 6:
	case 7:
	case 9:
	case 11:
		return 31;
		// Feb
	case 1:
		if (is_leap_year(m_offset + year))
			return 29;
		return 28;
	default:
		return 30;
	}
}

void NormalizeDateTime(DateTime* dateTime)
{
	if (dateTime->second >= SECS_PER_MINS)
	{
		dateTime->minute = (uint8_t)(dateTime->minute + dateTime->second / SECS_PER_MINS);
		dateTime->second = dateTime->second % SECS_PER_MINS;
	}
	if (dateTime->minute >= MINS_PER_HOUR)
	{

		dateTime->hour = (uint8_t)(dateTime->hour + dateTime->minute / MINS_PER_HOUR);
		dateTime->minute = dateTime->minute % MINS_PER_HOUR;

	}
	// larger than 23, definitely we have an extra day
	if (dateTime->hour >= HOURS_PER_DAY)
	{
		dateTime->date = (uint8_t)(dateTime->date + dateTime->hour / HOURS_PER_DAY);
		dateTime->hour = dateTime->hour % HOURS_PER_DAY;
	}
	// now the hour is 0-23
	if(dateTime->h12)
	{
		if(dateTime->hour >= HOURS_PER_DAY2)
		{
			if (dateTime->pm)
				dateTime->date++;
			dateTime->pm = !dateTime->pm;
			dateTime->hour = dateTime->hour % HOURS_PER_DAY2;
		}
	}else
		dateTime->pm = 0;

	// Adjust year first
	if (dateTime->month >= MNTH_PER_YEAR)
	{
		dateTime->year = (uint8_t)(dateTime->year + dateTime->month / MNTH_PER_YEAR) % 100;
		dateTime->month = dateTime->month % MNTH_PER_YEAR;
	}

	if(dateTime->date > 28)
	{
		uint8_t mdays = 0;
		do{
			mdays = GetMonthDays(dateTime->month, dateTime->year);
			if (dateTime->date <= mdays)
				break;
			dateTime->month++;
			dateTime->date = (uint8_t)(dateTime->date - mdays);
			if (dateTime->month >= MNTH_PER_YEAR)
			{
				dateTime->year = (uint8_t)(dateTime->year + dateTime->month / MNTH_PER_YEAR) % 100;
				dateTime->month = dateTime->month % MNTH_PER_YEAR;
			}
		}while(true);
	}
	dateTime->wday = (uint8_t)DayOfWeek(m_offset + dateTime->year, dateTime->month, dateTime->date);
}

uint64_t MakeTime(DateTime* dateTime)
{
	if (!dateTime)
		return 0;
	uint32_t now = 0;
	now = (uint32_t)(dateTime->year) * DAYS_PER_YEAR;
	// Leap Years
	for (int i = 1; i < dateTime->year; i++)
	{
		if (is_leap_year(m_offset + i))
		{
			++now;
			i += 3;
		}
	}
	const bool lY1 = is_leap_year(m_offset);
	const bool lY2 = is_leap_year(m_offset + dateTime->year) && dateTime->month > 1;
	if (!dateTime->year)
	{
		if (lY1 && lY2)
			++now;
	}
	else
	{
		if (lY1)
			++now;
		if (lY2)
			++now;
	}
	now += (uint32_t)(month_days_sum[dateTime->month] + dateTime->date - 1);
	now *= HOURS_PER_DAY; // Convert to hours
	now += (uint32_t)(dateTime->hour)+((dateTime->h12&&dateTime->pm)?12:0);
	now *= MINS_PER_HOUR; // Convert to minutes
	now += (uint32_t)dateTime->minute;
	now *= SECS_PER_MINS; // Convert to seconds
	return now + (uint32_t)dateTime->second;
}
bool GmtTime(DateTime* dateTime, uint64_t time)
{
	if (!dateTime)
		return true;
	uint32_t lY1 = is_leap_year(m_offset);
	uint64_t days = time / SECS_PER_DAYS;
	if (36524 + lY1 <= days) // larger than 100 years
	{
		dateTime->year = 99;
		dateTime->month = 11;
		dateTime->date = 31;
		dateTime->wday = DayOfWeek(m_offset + 99, 11, 31);
		if(dateTime->h12)
		{
			dateTime->hour = 11;
			dateTime->pm = 1;
		}else
		{
			dateTime->hour = 23;
			dateTime->pm = 0;
		}
		dateTime->minute = dateTime->second = 59;
		time = 36525U * SECS_PER_DAYS - 1U;
		return false;
	}
	uint64_t secs = time % SECS_PER_DAYS;;
	dateTime->year = (uint8_t)(((days + 1 - lY1) / DAYS_PER_4YEARS) * 4);
	if (dateTime->year)
	{
		days = (days + 1 - lY1) % DAYS_PER_4YEARS;
		lY1 = 1;
	}
	if (days >= DAYS_PER_YEAR + lY1)
	{
		dateTime->year += (days - lY1) / DAYS_PER_YEAR;
		days = (days - lY1) % DAYS_PER_YEAR;
		lY1 = is_leap_year(m_offset + dateTime->year);
	}
	if (days < month_days_sum[MARCH] + lY1)
	{
		days++;
		dateTime->month = days > month_days_sum[FEBRUARY];
		if (dateTime->month)
			dateTime->date = days - month_days_sum[FEBRUARY];
		else
			dateTime->date = days;
	}
	else
	{
		days -= lY1;
		for (dateTime->month = APRIL; dateTime->month < 12; dateTime->month++)
		{
			if (days < month_days_sum[dateTime->month])
			{
				dateTime->month--;
				break;
			}
		}
		if (dateTime->month == 12)
			dateTime->month--;
		dateTime->date = (uint8_t)(days - month_days_sum[dateTime->month] + 1);
	}
	dateTime->hour = (uint8_t)(secs / SECS_PER_HOUR);
	if(dateTime->h12)
	{
		dateTime->pm = dateTime->hour>=HOURS_PER_DAY2;
		dateTime->hour = dateTime->hour%HOURS_PER_DAY2;
	}
	else
		dateTime->pm = dateTime->hour>=HOURS_PER_DAY2;
	secs = secs % SECS_PER_HOUR;
	dateTime->minute = (uint8_t)(secs / SECS_PER_MINS);
	dateTime->second = (uint8_t)(secs % SECS_PER_MINS);
	dateTime->wday = DayOfWeek(m_offset + dateTime->year, dateTime->month, dateTime->date);
	return dateTime;
}

int CompareDateTime(DateTime* ltime, DateTime* rtime)
{
	int compare = 0;
	compare = (ltime->year > rtime->year) - (ltime->year < rtime->year);
	if(compare)
		return compare;
	compare = (ltime->month > rtime->month) - (ltime->month < rtime->month);
	if(compare)
		return compare;
	compare = (ltime->date > rtime->date) - (ltime->date < rtime->date);
	if(compare)
		return compare;
	// Convert 24 hours if necessary
	uint8_t hour[2] = {ltime->hour + ((ltime->h12&&ltime->pm)?12:0),rtime->hour+((rtime->h12&&rtime->pm)?12:0)};
	compare = (hour[0] > hour[1]) - (hour[0] < hour[1]);
	if(compare)
		return compare;
	compare = (ltime->minute > rtime->minute) - (ltime->minute < rtime->minute);
	if(compare)
		return compare;
	compare = (ltime->second > rtime->second) - (ltime->second < rtime->second);
	return compare;
}

uint64_t SubtructDateTime(int* sign, DateTime* leftTime, DateTime* rightTime)
{
	sign[0] = CompareDateTime(leftTime, rightTime);
	if (!sign[0])
		return 0;
	DateTime* ltime = NULL;
	DateTime* rtime = NULL;
	if (sign[0] < 0)
	{
		ltime = rightTime;
		rtime = leftTime;
		sign[0] = -1;
	}
	else
	{
		ltime = leftTime;
		rtime = rightTime;
		sign[0] = 1;
	}
	uint64_t timeDiff = (uint64_t)(ltime->year - rtime->year) * DAYS_PER_YEAR;
	// Leap Years
	for (int i = rtime->year + 1; i < ltime->year; i++)
	{
		if (is_leap_year(m_offset + i))
		{
			++timeDiff;
			i += 3;
		}
	}

	const bool lY1 = is_leap_year(m_offset + rtime->year) && (rtime->month < 2 || (rtime->month == 2 && rtime->date < 29));
	const bool lY2 = is_leap_year(m_offset + ltime->year) && (ltime->month > 2 || (ltime->month == 2 && ltime->date > 28));
	if (rtime->year == ltime->year)
	{
		if (lY1 && lY2)
			++timeDiff;
	}
	else
	{
		if (lY1)
			++timeDiff;
		if (lY2)
			++timeDiff;
	}
	timeDiff += (uint64_t)month_days_sum[ltime->month] + ltime->date;
	timeDiff -= (uint64_t)month_days_sum[rtime->month] + rtime->date;
	timeDiff *= HOURS_PER_DAY; // Convert to hours
	timeDiff += (uint64_t)(ltime->hour + ((ltime->h12&&ltime->pm)?12:0));
	timeDiff -= (uint64_t)(rtime->hour + ((rtime->h12&&rtime->pm)?12:0));
	timeDiff *= MINS_PER_HOUR; // Convert to minutes
	timeDiff += (uint64_t)ltime->minute;
	timeDiff -= (uint64_t)rtime->minute;
	timeDiff *= SECS_PER_MINS; // Convert to seconds
	timeDiff += (uint64_t)ltime->second;
	timeDiff -= (uint64_t)rtime->second;

	return timeDiff;
}
int IsoStringToBytes(const char* stime, char** remain,  DateTime* dateTime)
{
	int year = 0;
	int sz = sscanf(stime, "%04d-%02hhu-%02hhuT%02hhu:%02hhu:%02hhu", &year,
		&dateTime->month, &dateTime->date, &dateTime->hour, &dateTime->minute, &dateTime->second);
	dateTime->year = (year-m_offset)%100;
	int loc = 0;
	do
	{
		if (sz < 1)
			break;
		loc += 4;
		if (sz < 2)
			break;
		loc += 3;
		dateTime->month--;
		loc += (sz-2)*3;
	} while (false);
	if (remain)
		*remain = (char*)(stime + loc);
	dateTime->wday = DayOfWeek(dateTime->year, dateTime->month, dateTime->date);
	if(dateTime->h12)
	{
		dateTime->pm = (dateTime->hour>=HOURS_PER_DAY2);
		dateTime->hour = dateTime->hour%HOURS_PER_DAY2;
	}
	return sz;
}

int TimeToISOString(char* timeBuffer, size_t timeBufferLength, DateTime* dateTime)
{
	// Support 2000-2100
	return snprintf(timeBuffer, timeBufferLength, "%04u-%02hu-%02huT%02hu:%02hu:%02hu", ((unsigned int)(dateTime->year)) + m_offset, dateTime->month + 1,
		dateTime->date, dateTime->hour+((dateTime->h12&&dateTime->pm)?12:0), dateTime->minute, dateTime->second);
}

#define RADIAN(x) (x*0.017453293f)
#define DEGREE(x) (x/0.017453293f)

void CalculateSunBoth(int* output, double longitude, double latitude, DateTime* dateTime, int localOffset)
{
	const double zenith = 90.8;
	uint16_t N1 = (uint16_t)((275 * (dateTime->month + 1)) / 9);
	uint16_t N2 = (uint16_t)((10 + dateTime->month) / 12);
	uint16_t N3 = (uint16_t)(1 + (dateTime->year + m_offset - 4 * ((dateTime->year + m_offset) / 4) + 2) / 3);
	uint16_t N = (uint16_t)(N1 - (N2 * N3) + dateTime->date - 30); //N=day of year
	double lngHour = longitude / 15;					  //longitude to hour

	double tRise, tSet;

	tRise = N + ((6 - lngHour) / 24);								//approximate time
	tSet = N + ((18 - lngHour) / 24);								//approximate time

	double MRise = (0.9856 * tRise) - 3.289;
	double MSet = (0.9856 * tSet) - 3.289;
	//sun's mean anomaly
	double LRise = MRise + (1.916 * sin(RADIAN(MRise))) + (0.020 * sin(RADIAN(2 * MRise))) + 282.634;		//sun's true longitude
	double LSet = MSet + (1.916 * sin(RADIAN(MSet))) + (0.020 * sin(RADIAN(2 * MSet))) + 282.634;		//sun's true longitude
	if (LRise < 0)													//adjust [0,360)
	{
		LRise += 360;
	}
	else if (LRise >= 360)
	{
		LRise -= 360;
	}
	if (LSet < 0)													//adjust [0,360)
	{
		LSet += 360;
	}
	else if (LSet >= 360)
	{
		LSet -= 360;
	}
	double RARise = DEGREE(atan(0.91764 * tan(RADIAN(LRise))));		//sun's right ascension
	double RASet = DEGREE(atan(0.91764 * tan(RADIAN(LSet))));
	if (RARise < 0)													//adjust [0,360)
	{
		RARise += 360;
	}
	else if (RARise >= 360)
	{
		RARise -= 360;
	}
	if (RASet < 0)													//adjust [0,360)
	{
		RASet += 360;
	}
	else if (RASet >= 360)
	{
		RASet -= 360;
	}

	uint16_t LquadrantRise = (uint16_t)((floor(LRise / 90)) * 90);
	uint16_t LquadrantSet = (uint16_t)((floor(LSet / 90)) * 90);
	uint16_t RAquadrantRise = (uint16_t)((floor(RARise / 90)) * 90);
	uint16_t RAquadrantSet = (uint16_t)((floor(RASet / 90)) * 90);
	RARise = RARise + (LquadrantRise - RAquadrantRise);
	RASet = RASet + (LquadrantSet - RAquadrantSet);
	RARise /= 15;														//convert to hours
	RASet /= 15;
	double sinDecRise = 0.39782 * sin(RADIAN(LRise));
	double sinDecSet = 0.39782 * sin(RADIAN(LSet));
	double cosDecRise = cos(asin(sinDecRise));							//Sun's declination
	// double cosDecSet = cos(asin(sinDecSet));
	double cosHRise = (cos(RADIAN(zenith)) - (sinDecRise * sin(RADIAN(latitude)))) / (cosDecRise * cos(RADIAN(latitude))); //Sun's local hour angle
	double cosHSet = (cos(RADIAN(zenith)) - (sinDecSet * sin(RADIAN(latitude)))) / (cosDecRise * cos(RADIAN(latitude))); //Sun's local hour angle

	if (
		cosHRise > 1 || //the sun never rises on this location (on the specified date)
		cosHSet > 1 || //the sun never rises on this location (on the specified date)
		cosHRise < -1 || //the sun never sets on this location (on the specified date)
		cosHSet < -1 //the sun never sets on this location (on the specified date)
		)
	{
		memset(output, 0, SUN_OUT_BYTES*sizeof(int));
		return;
	}
	double HRise, HSet;

	HRise = 360 - DEGREE(acos(cosHRise));
	HSet = DEGREE(acos(cosHRise));

	HRise /= 15;														//convert into hours
	HSet /= 15;
	double TRise = HRise + RARise - (0.06571 * tRise) - 6.622;					//local mean time of rising/setting
	double TSet = HSet + RASet - (0.06571 * tSet) - 6.622;
	double UTRise = TRise - lngHour;										//adjust back to UTC
	double UTSet = TSet - lngHour;
	while (UTRise < 0)													//adjust [0,24)
	{
		UTRise += 24;
	}
	while (UTRise >= 24)
	{
		UTRise -= 24;
	}
	while (UTSet < 0)													//adjust [0,24)
	{
		UTSet += 24;
	}
	while (UTSet >= 24)
	{
		UTSet -= 24;
	}
	output[SUN_RISE_HOUR] = (int8_t)(UTRise + localOffset);
	double tempRise = UTRise + localOffset - output[SUN_RISE_HOUR];
	output[SUN_RISE_MINS] = (int8_t)round(60 * tempRise);
	if (output[SUN_RISE_HOUR] < 0)
		output[SUN_RISE_HOUR] = 24 - (-output[SUN_RISE_HOUR]) % 24;
	else
		output[SUN_RISE_HOUR] = output[SUN_RISE_HOUR] % 24;
	if (output[SUN_RISE_MINS] < 0)
		output[SUN_RISE_MINS] = 60 - (-output[SUN_RISE_MINS]) % 60;
	else
		output[SUN_RISE_MINS] = output[SUN_RISE_MINS] % 60;

	output[SUN_SET_HOUR] = (int8_t)(UTSet + localOffset);
	double tempSet = UTSet + localOffset - output[SUN_SET_HOUR];
	output[SUN_SET_MINS] = (int8_t)round(60 * tempSet);
	if (output[SUN_SET_HOUR] < 0)
		output[SUN_SET_HOUR] = 24 - (-output[SUN_SET_HOUR]) % 24;
	else
		output[SUN_SET_HOUR] = output[SUN_SET_HOUR] % 24;
	if (output[SUN_SET_MINS] < 0)
		output[SUN_SET_MINS] = 60 - (-output[SUN_SET_MINS]) % 60;
	else
		output[SUN_SET_MINS] = output[SUN_SET_MINS] % 60;
}

void DateTimeToTm(struct tm* tmStruct, DateTime* dateTime)
{
	tmStruct->tm_year = (int)dateTime->year + m_offset - 1900;
	tmStruct->tm_mon  = dateTime->month;
	tmStruct->tm_hour = dateTime->hour + ((dateTime->h12 && dateTime->pm) ? 12 : 0);
	tmStruct->tm_mday = dateTime->date;
	tmStruct->tm_wday = (dateTime->wday-SUNDAY_INDEX)%DAYS_PER_WEEK;
	tmStruct->tm_min = dateTime->minute;
	tmStruct->tm_sec = dateTime->second;
}
