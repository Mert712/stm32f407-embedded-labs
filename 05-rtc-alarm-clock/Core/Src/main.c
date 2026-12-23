/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include "IO_SSD1306.h"
#include "Button.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef enum {
  SEC_CLOCK = 0,
  SEC_ALARM
} ActiveSection;

typedef enum {
  UI_NORMAL = 0,
  UI_EDIT_CLOCK,
  UI_EDIT_ALARM
} UiMode;

typedef enum {
  ALARM_MATCH_DATE = 0,
  ALARM_MATCH_WDAY,
  ALARM_MATCH_DAILY
} AlarmMatchMode;

typedef struct {
  uint8_t hours;
  uint8_t minutes;
  uint8_t seconds;
  uint8_t date;
  uint8_t wday;
  uint8_t enabled;
  AlarmMatchMode matchMode;
  uint8_t duration;
} AlarmConfig;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define WHO_AM_I (0x0F)
#define CTRL_REG3 (0x23)
#define CTRL_REG4 (0x20)
#define CTRL_REG5 (0x24)
#define CTRL_REG6 (0x25)
#define FIFO_CTRL (0x2E)
#define OUT_X (0x29)
#define OUT_Y (0x2B)
#define OUT_Z (0x2D)
#define FIFO_SRC (0x2F)
#define FEET_PER_METER 3.28084f

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

// Analog saat koordinat ve yaricap ayarlari (sag panel)
#define CLOCK_CX 99
#define CLOCK_CY 37
#define CLOCK_R  25

// Mavi buton (PA0) ayar ve zaman asimi sabitleri (TIM7 = 20 ms periyot)
#define BTN_DOUBLE_TICKS     12U
#define BTN_LONG_TICKS       35U
#define BTN_REPEAT_TICKS      6U
#define EDIT_TIMEOUT_MS   12000U
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
I2C_HandleTypeDef hi2c1;

RTC_HandleTypeDef hrtc;

SPI_HandleTypeDef hspi1;

TIM_HandleTypeDef htim1;
TIM_HandleTypeDef htim2;
TIM_HandleTypeDef htim4;
TIM_HandleTypeDef htim7;

/* USER CODE BEGIN PV */
// Display
OLED* oled = &(OLED) { 0 };
// Distance
uint32_t ch1_rising, ch2_falling;
float pwm_freq, pwm_duty, distance;
// Accelerometer axes
float g, x, y, z;
// Humidity sensor
uint8_t RH1, RH2, TC1, TC2, SUM, CHECK;
uint32_t pMillis, cMillis;
float tCelsius = 0;
float tFahrenheit = 0;
float RH = 0;
// RTC & Alarm & UI state
uint8_t nAlarm = 0;
static const char * const WEEK_DAYS[7] = { "MON", "TUE", "WED", "THU", "FRI", "SAT", "SUN" };

static ButtonST blueBtn;
static volatile ActiveSection activeSection = SEC_CLOCK;
static volatile UiMode uiMode = UI_NORMAL;
static volatile uint8_t editField = 0;
static volatile bool is12Hour = true;
static volatile bool alarmRinging = false;
static volatile uint32_t alarmStartTick = 0;
static volatile uint32_t lastBtnActivityTick = 0;
static volatile uint8_t blinkState = 1;
static volatile uint8_t blinkDiv = 0;
static volatile uint8_t screenDiv = 0;
static volatile bool forceScreenUpdate = false;
static volatile bool ignoreLongHoldUntilRelease = false;

static RTC_TimeTypeDef editTime = {0};
static RTC_DateTypeDef editDate = {0};
static bool edit12Hour = true;
static AlarmConfig alarmCfg = { 14, 20, 30, 15, RTC_WEEKDAY_TUESDAY, 1, ALARM_MATCH_DATE, 20 };
static AlarmConfig editAlarm = {0};
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
static void MX_SPI1_Init(void);
static void MX_TIM1_Init(void);
static void MX_TIM2_Init(void);
static void MX_TIM4_Init(void);
static void MX_TIM7_Init(void);
static void MX_RTC_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
int _write(int32_t file, uint8_t* ptr, int32_t len) {
  int i = 0;
  for (i = 0; i < len; i++)
    ITM_SendChar((*ptr++));
  return len;
}

// Prints formatted text on OLED (supports floats via vsnprintf)
void PrintMessage(OLED *oledPtr, bool bSWVPrint, const char *msgFmt, ...) {
  va_list varg;
  char message[100];
  va_start(varg, msgFmt);
  vsnprintf(message, sizeof(message), msgFmt, varg);
  va_end(varg);
  if (bSWVPrint)
    printf("%s", message);
  printText(oledPtr, message);
}

static void PrintField(OLED *oledPtr, bool highlight, const char *msgFmt, ...) {
  va_list varg;
  char message[32];
  va_start(varg, msgFmt);
  vsnprintf(message, sizeof(message), msgFmt, varg);
  va_end(varg);
  if (highlight)
    swapTextBGColor(oledPtr);
  printText(oledPtr, message);
  if (highlight)
    swapTextBGColor(oledPtr);
}

static bool IsLeapYear(uint16_t year) {
  return ((year % 4U) == 0U) && (((year % 100U) != 0U) || ((year % 400U) == 0U));
}

static uint8_t GetMonthDays(uint8_t month1to12, uint8_t year0to99) {
  static const uint8_t days[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
  if (month1to12 < 1U || month1to12 > 12U)
    return 31U;
  if (month1to12 == 2U && IsLeapYear(2000U + (uint16_t)year0to99))
    return 29U;
  return days[month1to12 - 1U];
}

// Returns STM32 weekday constant (1=MON .. 7=SUN)
static uint8_t CalcWeekDay(uint8_t year0to99, uint8_t month1to12, uint8_t day1to31) {
  static const uint8_t t[12] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
  int y = 2000 + (int)year0to99;
  uint8_t m = (month1to12 >= 1U && month1to12 <= 12U) ? (uint8_t)(month1to12 - 1U) : 0U;
  if (m < 2U)
    y -= 1;
  uint8_t idx = (uint8_t)((y + y / 4 - y / 100 + y / 400 + (int)t[m] + (int)day1to31 + 6) % 7);
  return (uint8_t)(idx + 1U);
}

static uint8_t ParseTwoDigits(const char *p) {
  uint8_t d0 = (p[0] >= '0' && p[0] <= '9') ? (uint8_t)(p[0] - '0') : 0U;
  uint8_t d1 = (p[1] >= '0' && p[1] <= '9') ? (uint8_t)(p[1] - '0') : 0U;
  return (uint8_t)(d0 * 10U + d1);
}

static void ParseCompileDateTime(RTC_TimeTypeDef *t, RTC_DateTypeDef *d) {
  const char *cDate = __DATE__; // e.g. "Dec 15 2026"
  const char *cTime = __TIME__; // e.g. "09:50:12"
  uint8_t month = 1U;

  if (strncmp(cDate, "Jan", 3) == 0) month = 1U;
  else if (strncmp(cDate, "Feb", 3) == 0) month = 2U;
  else if (strncmp(cDate, "Mar", 3) == 0) month = 3U;
  else if (strncmp(cDate, "Apr", 3) == 0) month = 4U;
  else if (strncmp(cDate, "May", 3) == 0) month = 5U;
  else if (strncmp(cDate, "Jun", 3) == 0) month = 6U;
  else if (strncmp(cDate, "Jul", 3) == 0) month = 7U;
  else if (strncmp(cDate, "Aug", 3) == 0) month = 8U;
  else if (strncmp(cDate, "Sep", 3) == 0) month = 9U;
  else if (strncmp(cDate, "Oct", 3) == 0) month = 10U;
  else if (strncmp(cDate, "Nov", 3) == 0) month = 11U;
  else if (strncmp(cDate, "Dec", 3) == 0) month = 12U;

  d->Year = ParseTwoDigits(cDate + 9);
  d->Month = month;
  d->Date = ParseTwoDigits(cDate + 4);
  if (d->Date == 0U)
    d->Date = 1U;
  d->WeekDay = CalcWeekDay(d->Year, d->Month, d->Date);

  t->Hours = ParseTwoDigits(cTime);
  t->Minutes = ParseTwoDigits(cTime + 3);
  t->Seconds = ParseTwoDigits(cTime + 6);
  t->TimeFormat = RTC_HOURFORMAT12_AM;
  t->DayLightSaving = RTC_DAYLIGHTSAVING_NONE;
  t->StoreOperation = RTC_STOREOPERATION_RESET;
}

static uint32_t CompileSignature(void) {
  const char *s = __DATE__ " " __TIME__;
  uint32_t hash = 2166136261U;
  while (*s) {
    hash ^= (uint8_t)(*s++);
    hash *= 16777619U;
  }
  return hash;
}

static void FormatHourDisplay(uint8_t h24, bool use12h, uint8_t *dispHour, const char **ampm) {
  if (!use12h) {
    *dispHour = h24 % 24U;
    *ampm = "";
    return;
  }
  uint8_t h = h24 % 12U;
  *dispHour = (h == 0U) ? 12U : h;
  *ampm = (h24 >= 12U) ? "PM" : "AM";
}

static void SaveConfigToBackup(void) {
  HAL_PWR_EnableBkUpAccess();
  uint32_t r1 = (uint32_t)alarmCfg.hours |
                ((uint32_t)alarmCfg.minutes << 8) |
                ((uint32_t)alarmCfg.seconds << 16) |
                ((uint32_t)alarmCfg.date << 24);
  uint32_t r2 = (uint32_t)alarmCfg.wday |
                ((uint32_t)alarmCfg.enabled << 8) |
                ((uint32_t)alarmCfg.matchMode << 16) |
                ((uint32_t)alarmCfg.duration << 24);
  HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR1, r1);
  HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR2, r2);
  HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR3, is12Hour ? 1U : 0U);
}

static void LoadConfigFromBackup(void) {
  uint32_t r1 = HAL_RTCEx_BKUPRead(&hrtc, RTC_BKP_DR1);
  uint32_t r2 = HAL_RTCEx_BKUPRead(&hrtc, RTC_BKP_DR2);
  uint32_t r3 = HAL_RTCEx_BKUPRead(&hrtc, RTC_BKP_DR3);

  alarmCfg.hours = (uint8_t)((r1 & 0xFFU) % 24U);
  alarmCfg.minutes = (uint8_t)(((r1 >> 8) & 0xFFU) % 60U);
  alarmCfg.seconds = (uint8_t)(((r1 >> 16) & 0xFFU) % 60U);
  uint8_t dt = (uint8_t)((r1 >> 24) & 0xFFU);
  alarmCfg.date = (dt >= 1U && dt <= 31U) ? dt : 1U;

  uint8_t wd = (uint8_t)(r2 & 0xFFU);
  alarmCfg.wday = (wd >= 1U && wd <= 7U) ? wd : RTC_WEEKDAY_MONDAY;
  alarmCfg.enabled = (uint8_t)(((r2 >> 8) & 0xFFU) ? 1U : 0U);
  uint8_t mm = (uint8_t)((r2 >> 16) & 0xFFU);
  alarmCfg.matchMode = (mm <= ALARM_MATCH_DAILY) ? (AlarmMatchMode)mm : ALARM_MATCH_DATE;
  uint8_t dur = (uint8_t)((r2 >> 24) & 0xFFU);
  alarmCfg.duration = (dur >= 1U && dur <= 60U) ? dur : 20U;
  is12Hour = (r3 != 0U);
}

static void ApplyClockToRTC(const RTC_TimeTypeDef *t, const RTC_DateTypeDef *d) {
  RTC_TimeTypeDef wt = *t;
  RTC_DateTypeDef wd = *d;
  wt.TimeFormat = RTC_HOURFORMAT12_AM;
  wt.DayLightSaving = RTC_DAYLIGHTSAVING_NONE;
  wt.StoreOperation = RTC_STOREOPERATION_RESET;
  wd.WeekDay = CalcWeekDay(wd.Year, wd.Month, wd.Date);

  HAL_PWR_EnableBkUpAccess();
  if (HAL_RTC_SetTime(&hrtc, &wt, RTC_FORMAT_BIN) != HAL_OK)
    Error_Handler();
  if (HAL_RTC_SetDate(&hrtc, &wd, RTC_FORMAT_BIN) != HAL_OK)
    Error_Handler();
  SaveConfigToBackup();
}

static void ApplyAlarmToRTC(const AlarmConfig *cfg) {
  HAL_PWR_EnableBkUpAccess();
  HAL_RTC_DeactivateAlarm(&hrtc, RTC_ALARM_A);

  if (!cfg->enabled) {
    SaveConfigToBackup();
    return;
  }

  RTC_AlarmTypeDef sAlarm = {0};
  sAlarm.AlarmTime.Hours = cfg->hours % 24U;
  sAlarm.AlarmTime.Minutes = cfg->minutes % 60U;
  sAlarm.AlarmTime.Seconds = cfg->seconds % 60U;
  sAlarm.AlarmTime.SubSeconds = 0;
  sAlarm.AlarmTime.TimeFormat = RTC_HOURFORMAT12_AM;
  sAlarm.AlarmTime.DayLightSaving = RTC_DAYLIGHTSAVING_NONE;
  sAlarm.AlarmTime.StoreOperation = RTC_STOREOPERATION_RESET;
  sAlarm.AlarmSubSecondMask = RTC_ALARMSUBSECONDMASK_ALL;
  sAlarm.Alarm = RTC_ALARM_A;

  if (cfg->matchMode == ALARM_MATCH_WDAY) {
    sAlarm.AlarmMask = RTC_ALARMMASK_NONE;
    sAlarm.AlarmDateWeekDaySel = RTC_ALARMDATEWEEKDAYSEL_WEEKDAY;
    sAlarm.AlarmDateWeekDay = (cfg->wday >= 1U && cfg->wday <= 7U) ? cfg->wday : RTC_WEEKDAY_MONDAY;
  } else if (cfg->matchMode == ALARM_MATCH_DAILY) {
    sAlarm.AlarmMask = RTC_ALARMMASK_DATEWEEKDAY;
    sAlarm.AlarmDateWeekDaySel = RTC_ALARMDATEWEEKDAYSEL_DATE;
    sAlarm.AlarmDateWeekDay = cfg->date;
  } else {
    sAlarm.AlarmMask = RTC_ALARMMASK_NONE;
    sAlarm.AlarmDateWeekDaySel = RTC_ALARMDATEWEEKDAYSEL_DATE;
    sAlarm.AlarmDateWeekDay = (cfg->date >= 1U && cfg->date <= 31U) ? cfg->date : 1U;
  }

  if (HAL_RTC_SetAlarm_IT(&hrtc, &sAlarm, RTC_FORMAT_BIN) != HAL_OK)
    Error_Handler();
  SaveConfigToBackup();
}

static void DrawAnalogClock(OLED *oledPtr, uint8_t hour24, uint8_t minute, uint8_t second) {
  drawCircle(oledPtr, CLOCK_CX, CLOCK_CY, CLOCK_R, SSD1306_WHITE);

  // 12 saat cizgisi (iceri dogru; 12, 3, 6, 9 biraz daha uzun)
  for (int i = 0; i < 12; i++) {
    float ang = (float)i * (M_PI / 6.0f) - (M_PI * 0.5f);
    float c = cosf(ang);
    float s = sinf(ang);
    int16_t rIn = (i % 3 == 0) ? (CLOCK_R - 4) : (CLOCK_R - 3);
    int16_t x0 = CLOCK_CX + (int16_t)lroundf((float)rIn * c);
    int16_t y0 = CLOCK_CY + (int16_t)lroundf((float)rIn * s);
    int16_t x1 = CLOCK_CX + (int16_t)lroundf((float)CLOCK_R * c);
    int16_t y1 = CLOCK_CY + (int16_t)lroundf((float)CLOCK_R * s);
    drawLine(oledPtr, x0, y0, x1, y1, SSD1306_WHITE);
  }

  // Akrep (saat), yelkovan (dakika), saniye ibresi
  float hAng = (((float)(hour24 % 12U) + (float)minute / 60.0f) * (M_PI / 6.0f)) - (M_PI * 0.5f);
  float mAng = (((float)minute + (float)second / 60.0f) * (M_PI / 30.0f)) - (M_PI * 0.5f);
  float sAng = ((float)second * (M_PI / 30.0f)) - (M_PI * 0.5f);

  drawLine(oledPtr, CLOCK_CX, CLOCK_CY,
           CLOCK_CX + (int16_t)lroundf(13.0f * cosf(hAng)),
           CLOCK_CY + (int16_t)lroundf(13.0f * sinf(hAng)), SSD1306_WHITE);
  drawLine(oledPtr, CLOCK_CX, CLOCK_CY,
           CLOCK_CX + (int16_t)lroundf(18.0f * cosf(mAng)),
           CLOCK_CY + (int16_t)lroundf(18.0f * sinf(mAng)), SSD1306_WHITE);
  drawLine(oledPtr, CLOCK_CX, CLOCK_CY,
           CLOCK_CX + (int16_t)lroundf(21.0f * cosf(sAng)),
           CLOCK_CY + (int16_t)lroundf(21.0f * sinf(sAng)), SSD1306_WHITE);

  fillCircle(oledPtr, CLOCK_CX, CLOCK_CY, 1, SSD1306_WHITE);
}

static void IncrementClockField(void) {
  switch (editField) {
    case 0:
      editTime.Hours = (uint8_t)((editTime.Hours + 1U) % 24U);
      break;
    case 1:
      editTime.Minutes = (uint8_t)((editTime.Minutes + 1U) % 60U);
      break;
    case 2:
      editTime.Seconds = (uint8_t)((editTime.Seconds + 1U) % 60U);
      break;
    case 3:
      edit12Hour = !edit12Hour;
      break;
    case 4:
      editDate.Year = (editDate.Year >= 39U) ? 20U : (uint8_t)(editDate.Year + 1U);
      break;
    case 5:
      editDate.Month = (editDate.Month >= 12U) ? 1U : (uint8_t)(editDate.Month + 1U);
      break;
    case 6: {
      uint8_t mdays = GetMonthDays(editDate.Month, editDate.Year);
      editDate.Date = (editDate.Date >= mdays) ? 1U : (uint8_t)(editDate.Date + 1U);
      break;
    }
    default:
      break;
  }
  uint8_t maxDay = GetMonthDays(editDate.Month, editDate.Year);
  if (editDate.Date > maxDay)
    editDate.Date = maxDay;
  editDate.WeekDay = CalcWeekDay(editDate.Year, editDate.Month, editDate.Date);
}

static void IncrementAlarmField(void) {
  switch (editField) {
    case 0:
      editAlarm.hours = (uint8_t)((editAlarm.hours + 1U) % 24U);
      break;
    case 1:
      editAlarm.minutes = (uint8_t)((editAlarm.minutes + 1U) % 60U);
      break;
    case 2:
      editAlarm.seconds = (uint8_t)((editAlarm.seconds + 1U) % 60U);
      break;
    case 3:
      if (editAlarm.matchMode == ALARM_MATCH_WDAY)
        editAlarm.wday = (editAlarm.wday >= 7U) ? 1U : (uint8_t)(editAlarm.wday + 1U);
      else if (editAlarm.matchMode == ALARM_MATCH_DATE)
        editAlarm.date = (editAlarm.date >= 31U) ? 1U : (uint8_t)(editAlarm.date + 1U);
      break;
    case 4:
      editAlarm.enabled = !editAlarm.enabled;
      break;
    case 5:
      editAlarm.matchMode = (AlarmMatchMode)((editAlarm.matchMode + 1U) % 3U);
      break;
    case 6:
      editAlarm.duration = (editAlarm.duration >= 60U) ? 5U : (uint8_t)(editAlarm.duration + 5U);
      break;
    default:
      break;
  }
}

static void SaveAndExitEdit(void) {
  if (uiMode == UI_EDIT_CLOCK) {
    is12Hour = edit12Hour;
    ApplyClockToRTC(&editTime, &editDate);
    printf("Clock saved: %02u/%02u/%02u %02u:%02u:%02u\n",
           editDate.Year, editDate.Month, editDate.Date,
           editTime.Hours, editTime.Minutes, editTime.Seconds);
  } else if (uiMode == UI_EDIT_ALARM) {
    alarmCfg = editAlarm;
    ApplyAlarmToRTC(&alarmCfg);
    printf("Alarm saved: %02u:%02u:%02u (%s)\n",
           alarmCfg.hours, alarmCfg.minutes, alarmCfg.seconds,
           alarmCfg.enabled ? "EN" : "DS");
  }
  uiMode = UI_NORMAL;
  editField = 0;
  forceScreenUpdate = true;
}

static void StopAlarmRinging(void) {
  alarmRinging = false;
  HAL_GPIO_WritePin(LEDR_GPIO_Port, LEDR_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LEDB_GPIO_Port, LEDB_Pin, GPIO_PIN_RESET);
  forceScreenUpdate = true;
}

static void Button_TickHandler(void) {
  ButtonStateEN state = (HAL_GPIO_ReadPin(USER_BTN_GPIO_Port, USER_BTN_Pin) == GPIO_PIN_SET)
                            ? btnPressed
                            : btnReleased;
  HitButton(&blueBtn, state);

  uint32_t now = HAL_GetTick();

  // Alarm calma suresi kontrolu ve LED uyari yanip sonmesi
  if (alarmRinging) {
    if ((now - alarmStartTick) >= ((uint32_t)alarmCfg.duration * 1000U)) {
      StopAlarmRinging();
    } else {
      bool ledOn = (((now - alarmStartTick) / 160U) & 1U) != 0U;
      HAL_GPIO_WritePin(LEDR_GPIO_Port, LEDR_Pin, ledOn ? GPIO_PIN_SET : GPIO_PIN_RESET);
      HAL_GPIO_WritePin(LEDB_GPIO_Port, LEDB_Pin, ledOn ? GPIO_PIN_RESET : GPIO_PIN_SET);
    }
  }

  // Duzenleme modunda uzun sure hareketsizlik varsa otomatik kaydet ve cik
  if (uiMode != UI_NORMAL && (now - lastBtnActivityTick) >= EDIT_TIMEOUT_MS) {
    SaveAndExitEdit();
  }

  ButtonModeEN mode = blueBtn.btnMode;
  if (mode == btnModeReleased || mode == btnModePressed1 || mode == btnModePressed2 || mode == btnModeLong)
    return;

  lastBtnActivityTick = now;

  if (mode == btnModeLongReleased) {
    ignoreLongHoldUntilRelease = false;
    return;
  }

  // Alarm caliyorken mavi tusa basilinca alarmi sustur
  if (alarmRinging && (mode == btnModeSingle || mode == btnModeDouble || mode == btnModeLongFirst)) {
    StopAlarmRinging();
    return;
  }

  if (uiMode == UI_NORMAL) {
    if (mode == btnModeSingle) {
      activeSection = (activeSection == SEC_CLOCK) ? SEC_ALARM : SEC_CLOCK;
      forceScreenUpdate = true;
    } else if (mode == btnModeDouble) {
      if (activeSection == SEC_CLOCK) {
        is12Hour = !is12Hour;
        SaveConfigToBackup();
      } else {
        alarmCfg.enabled = !alarmCfg.enabled;
        ApplyAlarmToRTC(&alarmCfg);
      }
      forceScreenUpdate = true;
    } else if (mode == btnModeLongFirst) {
      if (activeSection == SEC_CLOCK) {
        HAL_RTC_GetTime(&hrtc, &editTime, RTC_FORMAT_BIN);
        HAL_RTC_GetDate(&hrtc, &editDate, RTC_FORMAT_BIN);
        edit12Hour = is12Hour;
        uiMode = UI_EDIT_CLOCK;
        printf("Edit Clock Mode\n");
      } else {
        editAlarm = alarmCfg;
        uiMode = UI_EDIT_ALARM;
        printf("Edit Alarm Mode\n");
      }
      editField = 0;
      blinkState = 1;
      blinkDiv = 0;
      ignoreLongHoldUntilRelease = true;
      forceScreenUpdate = true;
    }
    return;
  }

  // Duzenleme modunda tek tik (+1) / basili tutma (hizli +1) / cift tik (sonraki alan)
  bool isInc = (mode == btnModeSingle) ||
               (!ignoreLongHoldUntilRelease && (mode == btnModeLongFirst || mode == btnModeLongClicked));

  if (isInc) {
    if (uiMode == UI_EDIT_CLOCK)
      IncrementClockField();
    else
      IncrementAlarmField();
    blinkState = 1;
    blinkDiv = 0;
    forceScreenUpdate = true;
  } else if (mode == btnModeDouble) {
    editField++;
    if (uiMode == UI_EDIT_ALARM && editField == 3 && editAlarm.matchMode == ALARM_MATCH_DAILY)
      editField = 4;
    if (editField >= 7U) {
      SaveAndExitEdit();
    } else {
      blinkState = 1;
      blinkDiv = 0;
      forceScreenUpdate = true;
    }
  }
}

void TIM7_TickHandler(void) {
  Button_TickHandler();

  if (++blinkDiv >= 15U) { // ~300 ms blink toggle
    blinkDiv = 0;
    blinkState = !blinkState;
  }

  screenDiv++;
  if (screenDiv >= 5U || forceScreenUpdate) {
    screenDiv = 0;
    forceScreenUpdate = false;
    UpdateScreen_IRQHandler();
  }
}

void UpdateScreen_IRQHandler(void) {
  RTC_TimeTypeDef sTime = {0};
  RTC_DateTypeDef sDate = {0};
  HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN);
  HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN);

  const RTC_TimeTypeDef *dispTime = (uiMode == UI_EDIT_CLOCK) ? &editTime : &sTime;
  const RTC_DateTypeDef *dispDate = (uiMode == UI_EDIT_CLOCK) ? &editDate : &sDate;
  bool disp12h = (uiMode == UI_EDIT_CLOCK) ? edit12Hour : is12Hour;
  const AlarmConfig *dispAlarm = (uiMode == UI_EDIT_ALARM) ? &editAlarm : &alarmCfg;

  uint8_t clkBlink = (uiMode == UI_EDIT_CLOCK && blinkState) ? editField : 0xFFU;
  uint8_t almBlink = (uiMode == UI_EDIT_ALARM && blinkState) ? editField : 0xFFU;

  uint8_t dispH = 0;
  const char *ampm = "";
  FormatHourDisplay(dispTime->Hours, disp12h, &dispH, &ampm);

  uint8_t almH = 0;
  const char *almAmPm = "";
  FormatHourDisplay(dispAlarm->hours, disp12h, &almH, &almAmPm);

  clearDisplay(oled);
  setTextColor(oled, SSD1306_WHITE);
  setTextBGColor(oled, SSD1306_BLACK);
  setTextSize(oled, 1);

  // Satir 0 (Y=0): Saat (ornegin ">04:56:52 PM")
  setCursor(oled, 0, 0);
  printText(oled, (activeSection == SEC_CLOCK) ? ">" : " ");
  PrintField(oled, clkBlink == 0U, "%02u", dispH);
  printText(oled, ":");
  PrintField(oled, clkBlink == 1U, "%02u", dispTime->Minutes);
  printText(oled, ":");
  PrintField(oled, clkBlink == 2U, "%02u", dispTime->Seconds);
  if (disp12h) {
    printText(oled, " ");
    printText(oled, ampm);
  }

  // Satir 1 (Y=8): Tarih YY/MM/DD (yil/ay/gun)
  setCursor(oled, 0, 8);
  PrintField(oled, clkBlink == 4U, "%02u", dispDate->Year);
  printText(oled, "/");
  PrintField(oled, clkBlink == 5U, "%02u", dispDate->Month);
  printText(oled, "/");
  PrintField(oled, clkBlink == 6U, "%02u", dispDate->Date);

  // Satir 2 (Y=16): Gun + 12H/24H (ornegin "TUE 12H")
  setCursor(oled, 0, 16);
  uint8_t wdIdx = (dispDate->WeekDay >= 1U && dispDate->WeekDay <= 7U) ? (uint8_t)(dispDate->WeekDay - 1U) : 0U;
  PrintMessage(oled, false, "%s ", WEEK_DAYS[wdIdx]);
  PrintField(oled, clkBlink == 3U, "%s", disp12h ? "12H" : "24H");

  // Satir 3 (Y=24): Alarm basligi
  setCursor(oled, 0, 24);
  printText(oled, (activeSection == SEC_ALARM) ? ">Alarm A" : " Alarm A");

  // Satir 4 (Y=32): Alarm saati (ornegin "04:47:10")
  setCursor(oled, 0, 32);
  PrintField(oled, almBlink == 0U, "%02u", almH);
  printText(oled, ":");
  PrintField(oled, almBlink == 1U, "%02u", dispAlarm->minutes);
  printText(oled, ":");
  PrintField(oled, almBlink == 2U, "%02u", dispAlarm->seconds);

  // Satir 5 (Y=40): Alarm AM/PM, 12H/24H, hedef gun/tarih
  setCursor(oled, 0, 40);
  if (disp12h) {
    PrintMessage(oled, false, "%s 12H ", almAmPm);
  } else {
    printText(oled, "24H ");
  }
  if (dispAlarm->matchMode == ALARM_MATCH_WDAY) {
    uint8_t awIdx = (dispAlarm->wday >= 1U && dispAlarm->wday <= 7U) ? (uint8_t)(dispAlarm->wday - 1U) : 0U;
    PrintField(oled, almBlink == 3U, "%s", WEEK_DAYS[awIdx]);
  } else if (dispAlarm->matchMode == ALARM_MATCH_DAILY) {
    PrintField(oled, almBlink == 3U, "ALL");
  } else {
    PrintField(oled, almBlink == 3U, "%02u", dispAlarm->date);
  }

  // Satir 6 (Y=48): Alarm EN/DS, DATE/WDAY/DLY, sure
  setCursor(oled, 0, 48);
  PrintField(oled, almBlink == 4U, "%s", dispAlarm->enabled ? "EN" : "DS");
  printText(oled, " ");
  const char *modeStr = (dispAlarm->matchMode == ALARM_MATCH_WDAY) ? "WDAY" :
                        (dispAlarm->matchMode == ALARM_MATCH_DAILY) ? "DLY" : "DATE";
  PrintField(oled, almBlink == 5U, "%s", modeStr);
  printText(oled, " ");
  PrintField(oled, almBlink == 6U, "%u", dispAlarm->duration);

  // Satir 7 (Y=56): Alarm durum kutucuklari + DHT22 sicaklik
  if (dispAlarm->enabled)
    fillRect(oled, 0, 56, 5, 7, SSD1306_WHITE);
  else
    drawRect(oled, 0, 56, 5, 7, SSD1306_WHITE);

  if (alarmRinging && blinkState)
    fillRect(oled, 6, 56, 5, 7, SSD1306_WHITE);
  else
    drawRect(oled, 6, 56, 5, 7, SSD1306_WHITE);

  setCursor(oled, 13, 56);
  PrintMessage(oled, false, "%4.1f%cC", tCelsius, 0xF8);

  // Sag panel: Analog saat
  DrawAnalogClock(oled, dispTime->Hours, dispTime->Minutes, dispTime->Seconds);

  display(oled);
}

void Distance_IRQHandler()
{
  ch1_rising = HAL_TIM_ReadCapturedValue(&htim2, TIM_CHANNEL_1);
  ch2_falling = HAL_TIM_ReadCapturedValue(&htim2, TIM_CHANNEL_2) + 1;
  pwm_freq = (84000000.0f/ch1_rising)/(TIM2->PSC+1);
  pwm_duty = (ch2_falling*100.f)/ch1_rising;
  distance = ch2_falling / 58.0f;
  if(distance > 999.0f)
    distance = 999.0f;
}

// Transmit data to the specified address
void SPI_LIS3DSH_Tx(uint8_t adr, uint8_t data)
{
  // Select the device
  HAL_GPIO_WritePin(SPI_CS_GPIO_Port, SPI_CS_Pin, GPIO_PIN_RESET);
  // Send Data
  HAL_SPI_Transmit(&hspi1, &adr, 1, 10);
  HAL_SPI_Transmit(&hspi1, &data, 1, 10);
  // De-select the device
  HAL_GPIO_WritePin(SPI_CS_GPIO_Port, SPI_CS_Pin, GPIO_PIN_SET);
}

// Receive data
uint8_t SPI_LIS3DSH_Rx(uint8_t adr)
{
  uint8_t rx = 0;
  adr |= 0x80;
  HAL_GPIO_WritePin(SPI_CS_GPIO_Port, SPI_CS_Pin, GPIO_PIN_RESET);
  HAL_SPI_Transmit(&hspi1, &adr, 1, 10);
  HAL_SPI_Receive(&hspi1, &rx, 1, 10);
  HAL_GPIO_WritePin(SPI_CS_GPIO_Port, SPI_CS_Pin, GPIO_PIN_SET);
  return rx;
}

// Called by EXTI0_IRQHandler, indicates that measurements ready
void ACC_IRQHandler (void)
{
  __HAL_GPIO_EXTI_CLEAR_IT(GPIO_PIN_0);
  x = ((int8_t)SPI_LIS3DSH_Rx (OUT_X))/FEET_PER_METER;
  y = ((int8_t)SPI_LIS3DSH_Rx (OUT_Y))/FEET_PER_METER;
  z = ((int8_t)SPI_LIS3DSH_Rx (OUT_Z))/FEET_PER_METER;
  if (!alarmRinging) {
    HAL_GPIO_WritePin(LEDG_GPIO_Port, LEDG_Pin, x < -3.0f);
    HAL_GPIO_WritePin(LEDR_GPIO_Port, LEDR_Pin, x > 3.0f);
    HAL_GPIO_WritePin(LEDO_GPIO_Port, LEDB_Pin, y < -3.0f);
    HAL_GPIO_WritePin(LEDB_GPIO_Port, LEDO_Pin, y > 3.0f);
  }
}

// Initialize the accelerometer sensor
void LIS3DSH_Init()
{
  HAL_NVIC_DisableIRQ(EXTI0_IRQn);
  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_3, GPIO_PIN_SET);
  SPI_LIS3DSH_Tx (CTRL_REG6, 0x80);
  SPI_LIS3DSH_Tx (CTRL_REG3, 1);
  HAL_Delay(100);
  if(SPI_LIS3DSH_Rx (WHO_AM_I) == 0x3F)
  {
    SPI_LIS3DSH_Tx(CTRL_REG3, 0x48);
    SPI_LIS3DSH_Tx(CTRL_REG4, 0x47);
    SPI_LIS3DSH_Tx(CTRL_REG5, 0x48);
    SPI_LIS3DSH_Tx(CTRL_REG6, 0x64);
    SPI_LIS3DSH_Tx(FIFO_CTRL, 0x41);
  }
  else
  {
    SPI_LIS3DSH_Tx(CTRL_REG4, 0x47);
  }
  ACC_IRQHandler();
  HAL_NVIC_SetPriority(EXTI0_IRQn, 1, 0);
  HAL_NVIC_EnableIRQ(EXTI0_IRQn);
}

void microDelay (uint16_t delay)
{
  __HAL_TIM_SET_COUNTER(&htim1, 0);
  while (__HAL_TIM_GET_COUNTER(&htim1) < delay);
}

uint8_t DHT22_Start (void)
{
  uint8_t Response = 0;
  GPIO_InitTypeDef GPIO_InitStructPrivate = {0};
  GPIO_InitStructPrivate.Pin = DHT22_Pin;
  GPIO_InitStructPrivate.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStructPrivate.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStructPrivate.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(DHT22_GPIO_Port, &GPIO_InitStructPrivate); // set the pin as output
  HAL_GPIO_WritePin (DHT22_GPIO_Port, DHT22_Pin, 0); // pull the pin low
  microDelay (1300); // wait for 1300us
  HAL_GPIO_WritePin (DHT22_GPIO_Port, DHT22_Pin, 1); // pull the pin high
  microDelay (30); // wait for 30us
  GPIO_InitStructPrivate.Mode = GPIO_MODE_INPUT;
  GPIO_InitStructPrivate.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(DHT22_GPIO_Port, &GPIO_InitStructPrivate); // set the pin as input
  microDelay (40);
  if (!(HAL_GPIO_ReadPin (DHT22_GPIO_Port, DHT22_Pin)))
  {
    microDelay (80);
    if ((HAL_GPIO_ReadPin (DHT22_GPIO_Port, DHT22_Pin)))
      Response = 1;
  }
  pMillis = HAL_GetTick();
  cMillis = HAL_GetTick();
  while ((HAL_GPIO_ReadPin (DHT22_GPIO_Port, DHT22_Pin)) && pMillis + 2 > cMillis)
  {
    cMillis = HAL_GetTick();
  }
  return Response;
}

uint8_t DHT22_Read (void)
{
  uint8_t a, b = 0;
  for (a=0; a<8; a++)
  {
    pMillis = HAL_GetTick();
    cMillis = HAL_GetTick();
    while (!(HAL_GPIO_ReadPin (DHT22_GPIO_Port, DHT22_Pin)) && pMillis + 2 > cMillis)
    { // wait for the pin to go high
      cMillis = HAL_GetTick();
    }
    microDelay (40); // wait for 40 us
    if (!(HAL_GPIO_ReadPin (DHT22_GPIO_Port, DHT22_Pin))) // if the pin is low
      b &= ~(1<<(7-a));
    else
      b |= (1<<(7-a));
    pMillis = HAL_GetTick();
    cMillis = HAL_GetTick();
    while ((HAL_GPIO_ReadPin (DHT22_GPIO_Port, DHT22_Pin)) && pMillis + 2 > cMillis)
    { // wait for the pin to go low
      cMillis = HAL_GetTick();
    }
  }
  return b;
}

void AlarmHandler()
{
  printf("Alarm Occured!\n");
  nAlarm = nAlarm + 1;
  alarmRinging = true;
  alarmStartTick = HAL_GetTick();
  forceScreenUpdate = true;
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_SPI1_Init();
  MX_TIM1_Init();
  MX_TIM2_Init();
  MX_TIM4_Init();
  MX_TIM7_Init();
  MX_RTC_Init();
  /* USER CODE BEGIN 2 */
  setvbuf(stdout, NULL, _IONBF, 0);
  printf("Hello World.\n");
  InitButton(&blueBtn, BTN_DOUBLE_TICKS, BTN_LONG_TICKS, BTN_REPEAT_TICKS);

  OLED_Construct(oled, CHIP_SSD1306, 0, 128, 64);
  while (HAL_I2C_IsDeviceReady(&hi2c1, oled->i2caddr, 1, 10) != HAL_OK)
  {
    HAL_GPIO_TogglePin(LEDR_GPIO_Port, LEDR_Pin);
    HAL_Delay(1000);
  }
  printf("Start Screen\n");
  OLED_Init(oled, SSD1306_SWITCHCAPVCC, &hi2c1, NULL);
  HAL_GPIO_WritePin(LEDR_GPIO_Port, LEDR_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LEDG_GPIO_Port, LEDG_Pin, GPIO_PIN_SET);
  setCursor(oled, 0, 0);
  display(oled);
  HAL_Delay(1000);
  clearDisplay(oled);
  display(oled);
  printText(oled, "Hello World");
  display(oled);
  HAL_Delay(1000);

  printf("Start ultra-sonic Sensor\n");
  HAL_TIM_IC_Start(&htim2, TIM_CHANNEL_1);
  HAL_TIM_IC_Start(&htim2, TIM_CHANNEL_2);
  HAL_TIM_PWM_Start_IT(&htim4, TIM_CHANNEL_1);
  printf("Enable Accelerometer Sensor\n");
  __HAL_SPI_ENABLE(&hspi1);
  LIS3DSH_Init();
  printf("Enable microsecond delay\n");
  HAL_TIM_Base_Start(&htim1);
  printf("Start Screen Updater\n");
  HAL_TIM_Base_Start_IT(&htim7);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    // Mikrosaniye zamanlamasinin I2C ekran yenileme kesmesiyle bozulmamasi icin okuma sirasinda kesmeleri durdur
    HAL_NVIC_DisableIRQ(TIM7_IRQn);
    HAL_NVIC_DisableIRQ(TIM4_IRQn);
    HAL_NVIC_DisableIRQ(EXTI0_IRQn);
    if(DHT22_Start())
    {
      RH1 = DHT22_Read(); // First 8bits of humidity
      RH2 = DHT22_Read(); // Second 8bits of Relative humidity
      TC1 = DHT22_Read(); // First 8bits of Celsius
      TC2 = DHT22_Read(); // Second 8bits of Celsius
      SUM = DHT22_Read(); // Check sum
      CHECK = RH1 + RH2 + TC1 + TC2;
      if (CHECK == SUM)
      {
        if (TC1>127) // If TC1=10000000, negative temperature
        {
          tCelsius = (float)TC2/10*(-1);
        }
        else
        {
          tCelsius = (float)((TC1<<8)|TC2)/10;
        }
        tFahrenheit = tCelsius * 9/5 + 32;
        RH = (float)((RH1<<8)|RH2)/10;
      }
    }
    HAL_NVIC_EnableIRQ(EXTI0_IRQn);
    HAL_NVIC_EnableIRQ(TIM4_IRQn);
    HAL_NVIC_EnableIRQ(TIM7_IRQn);
    HAL_Delay(2000);
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_LSI|RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.LSIState = RCC_LSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 4;
  RCC_OscInitStruct.PLL.PLLN = 168;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 400000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief SPI1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI1_Init(void)
{

  /* USER CODE BEGIN SPI1_Init 0 */

  /* USER CODE END SPI1_Init 0 */

  /* USER CODE BEGIN SPI1_Init 1 */

  /* USER CODE END SPI1_Init 1 */
  /* SPI1 parameter configuration*/
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_256;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI1_Init 2 */
  HAL_Delay(100);
  /* USER CODE END SPI1_Init 2 */

}

/**
  * @brief TIM1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM1_Init(void)
{

  /* USER CODE BEGIN TIM1_Init 0 */

  /* USER CODE END TIM1_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM1_Init 1 */

  /* USER CODE END TIM1_Init 1 */
  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 167;
  htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim1.Init.Period = 65535;
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim1, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim1, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM1_Init 2 */

  /* USER CODE END TIM1_Init 2 */

}

/**
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_SlaveConfigTypeDef sSlaveConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_IC_InitTypeDef sConfigIC = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 83;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 4294967295;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_IC_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sSlaveConfig.SlaveMode = TIM_SLAVEMODE_RESET;
  sSlaveConfig.InputTrigger = TIM_TS_TI1FP1;
  sSlaveConfig.TriggerPolarity = TIM_INPUTCHANNELPOLARITY_RISING;
  sSlaveConfig.TriggerPrescaler = TIM_ICPSC_DIV1;
  sSlaveConfig.TriggerFilter = 0;
  if (HAL_TIM_SlaveConfigSynchro(&htim2, &sSlaveConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigIC.ICPolarity = TIM_INPUTCHANNELPOLARITY_RISING;
  sConfigIC.ICSelection = TIM_ICSELECTION_DIRECTTI;
  sConfigIC.ICPrescaler = TIM_ICPSC_DIV1;
  sConfigIC.ICFilter = 0;
  if (HAL_TIM_IC_ConfigChannel(&htim2, &sConfigIC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigIC.ICPolarity = TIM_INPUTCHANNELPOLARITY_FALLING;
  sConfigIC.ICSelection = TIM_ICSELECTION_INDIRECTTI;
  if (HAL_TIM_IC_ConfigChannel(&htim2, &sConfigIC, TIM_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */

}

/**
  * @brief TIM4 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM4_Init(void)
{

  /* USER CODE BEGIN TIM4_Init 0 */

  /* USER CODE END TIM4_Init 0 */

  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  /* USER CODE BEGIN TIM4_Init 1 */

  /* USER CODE END TIM4_Init 1 */
  htim4.Instance = TIM4;
  htim4.Init.Prescaler = 419;
  htim4.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim4.Init.Period = 49999;
  htim4.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim4.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_PWM_Init(&htim4) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim4, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 2;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim4, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM4_Init 2 */

  /* USER CODE END TIM4_Init 2 */
  HAL_TIM_MspPostInit(&htim4);

}

/**
  * @brief TIM7 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM7_Init(void)
{

  /* USER CODE BEGIN TIM7_Init 0 */

  /* USER CODE END TIM7_Init 0 */

  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM7_Init 1 */

  /* USER CODE END TIM7_Init 1 */
  htim7.Instance = TIM7;
  htim7.Init.Prescaler = 8399;
  htim7.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim7.Init.Period = 199;
  htim7.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim7) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim7, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM7_Init 2 */

  /* USER CODE END TIM7_Init 2 */

}

/**
  * @brief RTC Initialization Function
  * @param None
  * @retval None
  */
static void MX_RTC_Init(void)
{

  /* USER CODE BEGIN RTC_Init 0 */

  /* USER CODE END RTC_Init 0 */

  RTC_TimeTypeDef sTime = {0};
  RTC_DateTypeDef sDate = {0};

  /* USER CODE BEGIN RTC_Init 1 */

  /* USER CODE END RTC_Init 1 */

  /** Initialize RTC Only
  */
  hrtc.Instance = RTC;
  hrtc.Init.HourFormat = RTC_HOURFORMAT_24;
  hrtc.Init.AsynchPrediv = 127;
  hrtc.Init.SynchPrediv = 255;
  hrtc.Init.OutPut = RTC_OUTPUT_DISABLE;
  hrtc.Init.OutPutPolarity = RTC_OUTPUT_POLARITY_HIGH;
  hrtc.Init.OutPutType = RTC_OUTPUT_TYPE_OPENDRAIN;
  if (HAL_RTC_Init(&hrtc) != HAL_OK)
  {
    Error_Handler();
  }

  /* USER CODE BEGIN Check_RTC_BKUP */
  HAL_PWR_EnableBkUpAccess();
  uint32_t sig = CompileSignature();
  if (HAL_RTCEx_BKUPRead(&hrtc, RTC_BKP_DR0) == sig) {
    LoadConfigFromBackup();
    ApplyAlarmToRTC(&alarmCfg);
    return;
  }
  /* USER CODE END Check_RTC_BKUP */

  /** Initialize RTC and set the Time (14:20:00) and Date (26/12/15)
  */
  ParseCompileDateTime(&sTime, &sDate);
  sTime.Hours = 14U;
  sTime.Minutes = 20U;
  sTime.Seconds = 0U;
  if (HAL_RTC_SetTime(&hrtc, &sTime, RTC_FORMAT_BIN) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_RTC_SetDate(&hrtc, &sDate, RTC_FORMAT_BIN) != HAL_OK)
  {
    Error_Handler();
  }

  /* USER CODE BEGIN RTC_Init 2 */
  alarmCfg.hours = 14U;
  alarmCfg.minutes = 20U;
  alarmCfg.seconds = 30U;
  alarmCfg.date = sDate.Date;
  alarmCfg.wday = sDate.WeekDay;
  alarmCfg.enabled = 1U;
  alarmCfg.matchMode = ALARM_MATCH_DATE;
  alarmCfg.duration = 20U;
  is12Hour = true;

  ApplyAlarmToRTC(&alarmCfg);
  HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR0, sig);
  /* USER CODE END RTC_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
/* USER CODE BEGIN MX_GPIO_Init_1 */
/* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(SPI_CS_GPIO_Port, SPI_CS_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOD, LEDG_Pin|LEDO_Pin|LEDR_Pin|LEDB_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(DHT22_GPIO_Port, DHT22_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : USER_BTN_Pin */
  GPIO_InitStruct.Pin = USER_BTN_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(USER_BTN_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : SPI_CS_Pin */
  GPIO_InitStruct.Pin = SPI_CS_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(SPI_CS_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : LEDG_Pin LEDO_Pin LEDR_Pin LEDB_Pin */
  GPIO_InitStruct.Pin = LEDG_Pin|LEDO_Pin|LEDR_Pin|LEDB_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  /*Configure GPIO pin : DHT22_Pin */
  GPIO_InitStruct.Pin = DHT22_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(DHT22_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : PE0 */
  GPIO_InitStruct.Pin = GPIO_PIN_0;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI0_IRQn, 1, 0);
  HAL_NVIC_EnableIRQ(EXTI0_IRQn);

/* USER CODE BEGIN MX_GPIO_Init_2 */
/* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
