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
#include <string.h>
#include <math.h>
#include "IO_SSD1306.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef enum {
  WEATHER_KAR = 0,
  WEATHER_DOLU,
  WEATHER_YAGMUR,
  WEATHER_ACIK
} WeatherState;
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

// Grafik alani piksel sinirlari (T: 15..35 C, N: 0..100 %)
#define GRAPH_X0 14
#define GRAPH_Y0 2
#define GRAPH_W  60
#define GRAPH_H  54
#define GRAPH_X1 (GRAPH_X0 + GRAPH_W - 1)
#define GRAPH_Y1 (GRAPH_Y0 + GRAPH_H - 1)
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
I2C_HandleTypeDef hi2c1;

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

// Prints on console and LED display
void PrintMessage(OLED *oled, bool bSWVPrint, const char *msgFmt, ...) {
  va_list varg;
  char message[100];
  va_start(varg, msgFmt);
  vsniprintf(message, 100, msgFmt, varg);
  va_end(varg);
  if (bSWVPrint)
    printf("%s", message);
  printText(oled, message);
}

// Statik sade hava durumu ikonlari (animasyonsuz)
static const uint8_t BMP_ICON_KAR[] = {
  0x00, 0x40, 0x00, 0x01, 0x50, 0x00, 0x20, 0xE0, 0x80, 0x38, 0x43, 0x80,
  0x4C, 0xA6, 0x40, 0x0A, 0x4A, 0x00, 0x47, 0x5C, 0x40, 0x39, 0x53, 0x80,
  0x0A, 0xEA, 0x00, 0xBF, 0xFF, 0xA0, 0x0A, 0xEA, 0x00, 0x39, 0x53, 0x80,
  0x47, 0x5C, 0x40, 0x0A, 0x4A, 0x00, 0x4C, 0xA6, 0x40, 0x38, 0x43, 0x80,
  0x20, 0xE0, 0x80, 0x01, 0x50, 0x00, 0x00, 0x40, 0x00
}; // 19x19
static const uint8_t BMP_ICON_YAGMUR[] = {
  0x00, 0x7C, 0x00, 0x00, 0x01, 0xFF, 0x00, 0x00, 0x03, 0xFF, 0x80, 0x00,
  0x07, 0xFF, 0xCE, 0x00, 0x1F, 0xFF, 0xFE, 0x00, 0x7F, 0xFF, 0xFF, 0x00,
  0xFF, 0xFF, 0xFF, 0x00, 0xFF, 0xFF, 0xFF, 0x80, 0xFF, 0xFF, 0xFF, 0x80,
  0xFF, 0xFF, 0xFF, 0x80, 0x7F, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x03, 0x06, 0x0C, 0x00, 0x06, 0x0C, 0x18, 0x00,
  0x0C, 0x18, 0x30, 0x00, 0x18, 0x30, 0x60, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0xC1, 0x80, 0x00, 0x01, 0x83, 0x00, 0x00, 0x03, 0x06, 0x00, 0x00
}; // 26x21
static const uint8_t BMP_ICON_DOLU[] = {
  0x00, 0x7C, 0x00, 0x00, 0x01, 0xC7, 0x00, 0x00, 0x03, 0x01, 0x80, 0x00,
  0x06, 0x00, 0xCE, 0x00, 0x1C, 0x00, 0x33, 0x00, 0x70, 0x00, 0x01, 0x80,
  0xC0, 0x00, 0x00, 0xC0, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40,
  0x80, 0x00, 0x00, 0x40, 0x7F, 0xFF, 0xFF, 0x80, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x18, 0x00, 0x07, 0x8C, 0x3C, 0x00,
  0x07, 0x9E, 0x3C, 0x00, 0x03, 0x1E, 0x18, 0x00, 0x00, 0x0C, 0x00, 0x00,
  0x00, 0x61, 0x80, 0x00, 0x00, 0xF3, 0xC0, 0x00, 0x00, 0x61, 0x80, 0x00
}; // 26x21
static const uint8_t BMP_ICON_ACIK[] = {
  0x00, 0x20, 0x00, 0x00, 0x20, 0x00, 0x10, 0x20, 0x40, 0x08, 0x00, 0x80,
  0x00, 0xF8, 0x00, 0x03, 0xFE, 0x00, 0x07, 0xFF, 0x00, 0x0F, 0xFF, 0x80,
  0x0F, 0xFF, 0x80, 0x0F, 0xFF, 0x80, 0xEF, 0xFF, 0xB8, 0x0F, 0xFF, 0x80,
  0x0F, 0xFF, 0x80, 0x0F, 0xFF, 0x80, 0x07, 0xFF, 0x00, 0x03, 0xFE, 0x00,
  0x00, 0xF8, 0x00, 0x08, 0x00, 0x80, 0x10, 0x20, 0x40, 0x00, 0x20, 0x00,
  0x00, 0x20, 0x00
}; // 21x21

// Eksen ve alt ozet sayilari icin kucuk 3x5 piksel yazi tipi
static const uint8_t MINI_FONT[][5] = {
  { 7, 5, 5, 5, 7 }, // 0: '0'
  { 2, 6, 2, 2, 7 }, // 1: '1'
  { 7, 1, 7, 4, 7 }, // 2: '2'
  { 7, 1, 7, 1, 7 }, // 3: '3'
  { 5, 5, 7, 1, 1 }, // 4: '4'
  { 7, 4, 7, 1, 7 }, // 5: '5'
  { 7, 4, 7, 5, 7 }, // 6: '6'
  { 7, 1, 2, 2, 2 }, // 7: '7'
  { 7, 5, 7, 5, 7 }, // 8: '8'
  { 7, 5, 7, 1, 7 }, // 9: '9'
  { 0, 2, 7, 2, 0 }, // 10: '+'
  { 0, 7, 5, 7, 0 }, // 11: 'o'
  { 0, 0, 7, 0, 0 }, // 12: '-'
  { 1, 1, 2, 4, 4 }, // 13: '/'
  { 0, 0, 0, 0, 0 }  // 14: ' '
};

static int MiniFontIndex(char c)
{
  if (c >= '0' && c <= '9') return c - '0';
  if (c == '+') return 10;
  if (c == 'o') return 11;
  if (c == '-') return 12;
  if (c == '/') return 13;
  return 14;
}

static void DrawMiniText(int16_t x, int16_t y, const char *text)
{
  while (*text) {
    const uint8_t *rows = MINI_FONT[MiniFontIndex(*text++)];
    for (int16_t r = 0; r < 5; r++) {
      for (int16_t c = 0; c < 3; c++) {
        if (rows[r] & (1U << (2 - c))) {
          drawPixel(oled, x + c, y + r, SSD1306_WHITE);
        }
      }
    }
    x += 4;
  }
}

static float ClampFloat(float val, float minVal, float maxVal)
{
  if (val < minVal) return minVal;
  if (val > maxVal) return maxVal;
  return val;
}

static int16_t MapTempToX(float temp)
{
  float t = ClampFloat(temp, 15.0f, 35.0f);
  return (int16_t)(GRAPH_X0 + (t - 15.0f) * (float)(GRAPH_W - 1) / 20.0f + 0.5f);
}

static int16_t MapHumToY(float rh)
{
  float n = ClampFloat(rh, 0.0f, 100.0f);
  return (int16_t)(GRAPH_Y1 - n * (float)(GRAPH_H - 1) / 100.0f + 0.5f);
}

// Tahtadaki hava tahmini bolge sinirlarina gore durumu belirler
static WeatherState PredictWeather(float temp, float rh)
{
  float n_rain = 85.0f * (30.0f - temp) / 15.0f;
  float n_snow = 45.0f * (24.0f - temp) / 9.0f;
  float t_hail = 19.0f + rh * (7.0f / 22.67f);

  if (temp >= 30.0f || rh > n_rain)
    return WEATHER_ACIK;
  if (temp >= t_hail)
    return WEATHER_DOLU;
  if (temp < 24.0f && rh <= n_snow)
    return WEATHER_KAR;
  return WEATHER_YAGMUR;
}

// Sag tarafta sade, statik hava durumu simgesi ve ortalanmis durum metnini cizer
static void DrawWeatherStatus(WeatherState state)
{
  typedef struct {
    const uint8_t *bmp;
    int16_t x, y, w, h;
    const char *label;
  } WeatherIconSpec;

  static const WeatherIconSpec specs[] = {
    { BMP_ICON_KAR,    94, 7, 19, 19, "KAR"    },
    { BMP_ICON_DOLU,   90, 6, 26, 21, "DOLU"   },
    { BMP_ICON_YAGMUR, 90, 6, 26, 21, "YAGMUR" },
    { BMP_ICON_ACIK,   93, 6, 21, 21, "ACIK"   }
  };
  const WeatherIconSpec *s = &specs[(int)state];
  int16_t lx = 78 + (50 - ((int16_t)strlen(s->label) * 6 - 1)) / 2;

  drawTransparentBitmap(oled, s->x, s->y, s->bmp, s->w, s->h, SSD1306_WHITE);
  setCursor(oled, lx, 34);
  printText(oled, s->label);
}

// Sol tarafta sade N-T koordinat sistemini, bolge cizgilerini, sabit '+' ve hareketli 'O' noktalarini cizer
static void DrawWeatherGraph(float realT, float realRH, float testT, float testRH)
{
  int16_t px, py, ox, oy;

  // Kucuk 3x5 eksen etiketleri
  DrawMiniText(0, 1, "100");
  DrawMiniText(4, MapHumToY(50.0f) - 2, "50");
  DrawMiniText(8, GRAPH_Y1 - 4, "0");

  DrawMiniText(GRAPH_X0 - 3, GRAPH_Y1 + 3, "15");
  DrawMiniText(MapTempToX(30.0f) - 3, GRAPH_Y1 + 3, "30");
  DrawMiniText(GRAPH_X1 - 5, GRAPH_Y1 + 3, "35");

  // Ana cerceve ve 50 / 30 eksen isaretleri
  drawRect(oled, GRAPH_X0, GRAPH_Y0, GRAPH_W, GRAPH_H, SSD1306_WHITE);
  drawFastHLine(oled, GRAPH_X0 - 2, MapHumToY(50.0f), 2, SSD1306_WHITE);
  drawFastVLine(oled, MapTempToX(30.0f), GRAPH_Y1 + 1, 1, SSD1306_WHITE);

  // Bolge ayirma cizgileri
  drawLine(oled, MapTempToX(15.0f), MapHumToY(85.0f), MapTempToX(30.0f), MapHumToY(0.0f), SSD1306_WHITE);
  drawLine(oled, MapTempToX(15.0f), MapHumToY(45.0f), MapTempToX(24.0f), MapHumToY(0.0f), SSD1306_WHITE);
  drawLine(oled, MapTempToX(19.0f), MapHumToY(0.0f), MapTempToX(26.0f), MapHumToY(22.67f), SSD1306_WHITE);

  // Sabit '+' noktasi: Gercek DHT22 sicaklik ve nemi
  px = MapTempToX(realT);
  py = MapHumToY(realRH);
  fillCircle(oled, px, py, 2, SSD1306_BLACK);
  drawFastHLine(oled, px - 3, py, 7, SSD1306_WHITE);
  drawFastVLine(oled, px, py - 3, 7, SSD1306_WHITE);

  // Hareketli 'O' noktasi: Mesafe olcer (T) ve ivmeolcer g_y (N) ile degisen tahmin noktasi
  ox = MapTempToX(testT);
  oy = MapHumToY(testRH);
  fillCircle(oled, ox, oy, 2, SSD1306_BLACK);
  drawCircle(oled, ox, oy, 3, SSD1306_WHITE);
}

void UpdateScreen_IRQHandler(void) {
  char buf[16];

  if (hspi1.State == HAL_SPI_STATE_READY) {
    ACC_IRQHandler();
  }

  // O noktasi: Sıcaklık ultrasonik mesafeyle (0..400cm -> 15..35C), Nem ivmeolcer g_y ile (-10..+10 -> 0..100%)
  float d_clamped = ClampFloat(distance, 0.0f, 400.0f);
  float o_temp = 15.0f + (d_clamped * 20.0f / 400.0f);
  float o_rh = ClampFloat(50.0f + y * 5.2f, 0.0f, 100.0f);
  WeatherState state = PredictWeather(o_temp, o_rh);

  clearDisplay(oled);

  DrawWeatherGraph(tCelsius, RH, o_temp, o_rh);
  DrawWeatherStatus(state);

  // Sag altta yalnizca kucultulmus '+' ve 'o' sicaklik/nem ozetleri
  int tR = (int)lroundf(ClampFloat(tCelsius, -9.0f, 99.0f));
  int nR = (int)lroundf(ClampFloat(RH, 0.0f, 100.0f));
  int tO = (int)lroundf(o_temp);
  int nO = (int)lroundf(o_rh);

  snprintf(buf, sizeof(buf), "+%2d/%2d", tR, nR);
  DrawMiniText(78 + (50 - ((int16_t)strlen(buf) * 4 - 1)) / 2, 49, buf);
  snprintf(buf, sizeof(buf), "o%2d/%2d", tO, nO);
  DrawMiniText(78 + (50 - ((int16_t)strlen(buf) * 4 - 1)) / 2, 56, buf);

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
  HAL_GPIO_WritePin(LEDG_GPIO_Port, LEDG_Pin, x < -3.0f);
  HAL_GPIO_WritePin(LEDR_GPIO_Port, LEDR_Pin, x > 3.0f);
  HAL_GPIO_WritePin(LEDO_GPIO_Port, LEDB_Pin, y < -3.0f);
  HAL_GPIO_WritePin(LEDB_GPIO_Port, LEDO_Pin, y > 3.0f);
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
  /* USER CODE BEGIN 2 */
  printf("Hello World.\n");
  OLED_Construct(oled, CHIP_SSD1306, 0, 128, 64);
  while (HAL_I2C_IsDeviceReady(&hi2c1, oled->i2caddr, 1, 10) != HAL_OK)
  {
    HAL_GPIO_TogglePin(LEDR_GPIO_Port, LEDR_Pin);
    HAL_Delay(1000);
  }
  printf("Start Screen\n");
  OLED_Init(oled, SSD1306_SWITCHCAPVCC, &hi2c1, NULL);
  cp437(oled, true);
  setTextColor(oled, SSD1306_WHITE);
  setTextBGColor(oled, SSD1306_WHITE);
  setTextWrap(oled, false);
  HAL_GPIO_WritePin(LEDR_GPIO_Port, LEDR_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LEDG_GPIO_Port, LEDG_Pin, GPIO_PIN_SET);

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
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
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
  htim7.Init.Period = 4999; // 500 ms (degisebilen O noktasi guncelleme suresi arttirildi)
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
