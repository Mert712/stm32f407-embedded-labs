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
#include <math.h>
#include "IO_SSD1306.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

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
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
I2C_HandleTypeDef hi2c1;

SPI_HandleTypeDef hspi1;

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
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
static void MX_SPI1_Init(void);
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

// Alana gore (Area-proportional) bos kalan tepe ucgeninin orani:
// Dolu alan orani r = val / 10.0f ise bos kalan tepe ucgeninin alan orani (1 - r),
// benzer ucgende kenar/yukseklik olcek katsayisi k = sqrt(1 - r) olur.
// Boylece OledLib icindeki fillTriangle(WHITE) + fillTriangle(BLACK) + drawTriangle(WHITE) kullanilir.
static float CalcEmptyTipScale(float val)
{
  float r = val / 10.0f;
  if (r <= 0.0f) return 1.0f;
  if (r >= 1.0f) return 0.0f;
  return sqrtf(1.0f - r);
}

void UpdateScreen_IRQHandler (void)
{
  float k;
  int16_t h_empty, w_empty;
  if (hspi1.State == HAL_SPI_STATE_READY) {
    ACC_IRQHandler();
  }
  float z_clamped = z;
  if (z_clamped < -10.0f) z_clamped = -10.0f;
  if (z_clamped >  10.0f) z_clamped =  10.0f;

  clearDisplay(oled);
  g = sqrtf(x*x + y*y + z*z);

  // 1) Merkezdeki Z Kutusu (-10 ile +10 arasi, X=24..40, Y=24..40, 17x17 piksel)
  // !Libs/OledLib/IO_Graphics.c -> drawRect (Satir 528) ve fillRect (Satir 184)
  drawRect(oled, 24, 24, 17, 17, SSD1306_WHITE);
  int16_t z_fill = (int16_t)(((z_clamped + 10.0f) / 20.0f) * 17.0f + 0.5f);
  if (z_fill > 0) {
    fillRect(oled, 24, 41 - z_fill, 17, z_fill, SSD1306_WHITE);
  }

  // 2) Ust Ucgen (+Y): Taban Y=20 (X=24..40), Tepe (32, 4), Yukseklik H=16, Yari-taban W=8
  // !Libs/OledLib/IO_Graphics.c -> fillTriangle (Satir 618) ve drawTriangle (Satir 599)
  if (y > 0.0f) {
    k = CalcEmptyTipScale(y);
    h_empty = (int16_t)(16.0f * k + 0.5f);
    w_empty = (int16_t)(8.0f * k + 0.5f);
    fillTriangle(oled, 24, 20, 40, 20, 32, 4, SSD1306_WHITE);
    if (h_empty > 0 && w_empty > 0) {
      fillTriangle(oled, 32 - w_empty, 4 + h_empty, 32 + w_empty, 4 + h_empty, 32, 4, SSD1306_BLACK);
    }
  }
  drawTriangle(oled, 24, 20, 40, 20, 32, 4, SSD1306_WHITE);

  // 3) Alt Ucgen (-Y): Taban Y=44 (X=24..40), Tepe (32, 60), Yukseklik H=16, Yari-taban W=8
  if (y < 0.0f) {
    k = CalcEmptyTipScale(-y);
    h_empty = (int16_t)(16.0f * k + 0.5f);
    w_empty = (int16_t)(8.0f * k + 0.5f);
    fillTriangle(oled, 24, 44, 40, 44, 32, 60, SSD1306_WHITE);
    if (h_empty > 0 && w_empty > 0) {
      fillTriangle(oled, 32 - w_empty, 60 - h_empty, 32 + w_empty, 60 - h_empty, 32, 60, SSD1306_BLACK);
    }
  }
  drawTriangle(oled, 24, 44, 40, 44, 32, 60, SSD1306_WHITE);

  // 4) Sag Ucgen (+X): Taban X=44 (Y=24..40), Tepe (60, 32), Yukseklik H=16, Yari-taban W=8
  if (x > 0.0f) {
    k = CalcEmptyTipScale(x);
    h_empty = (int16_t)(16.0f * k + 0.5f);
    w_empty = (int16_t)(8.0f * k + 0.5f);
    fillTriangle(oled, 44, 24, 44, 40, 60, 32, SSD1306_WHITE);
    if (h_empty > 0 && w_empty > 0) {
      fillTriangle(oled, 60 - h_empty, 32 - w_empty, 60 - h_empty, 32 + w_empty, 60, 32, SSD1306_BLACK);
    }
  }
  drawTriangle(oled, 44, 24, 44, 40, 60, 32, SSD1306_WHITE);

  // 5) Sol Ucgen (-X): Taban X=20 (Y=24..40), Tepe (4, 32), Yukseklik H=16, Yari-taban W=8
  if (x < 0.0f) {
    k = CalcEmptyTipScale(-x);
    h_empty = (int16_t)(16.0f * k + 0.5f);
    w_empty = (int16_t)(8.0f * k + 0.5f);
    fillTriangle(oled, 20, 24, 20, 40, 4, 32, SSD1306_WHITE);
    if (h_empty > 0 && w_empty > 0) {
      fillTriangle(oled, 4 + h_empty, 32 - w_empty, 4 + h_empty, 32 + w_empty, 4, 32, SSD1306_BLACK);
    }
  }
  drawTriangle(oled, 20, 24, 20, 40, 4, 32, SSD1306_WHITE);

  // 6) Yanda (Sag Tarafta, X=68) Klasik Olcumler (X, Y, Z, G, Mesafe)
  setCursor(oled, 68, 4);
  PrintMessage(oled, false, "X:%4.0f", x);
  setCursor(oled, 68, 16);
  PrintMessage(oled, false, "Y:%4.0f", y);
  setCursor(oled, 68, 28);
  PrintMessage(oled, false, "Z:%4.0f", z);
  setCursor(oled, 68, 40);
  PrintMessage(oled, false, "G:%4.1f", g);
  setCursor(oled, 68, 52);
  PrintMessage(oled, false, "D:%4.0f", distance);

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
  HAL_GPIO_WritePin(LEDR_GPIO_Port, LEDR_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LEDG_GPIO_Port, LEDG_Pin, GPIO_PIN_SET);

  printf("Start ultra-sonic Sensor\n");
  HAL_TIM_IC_Start(&htim2, TIM_CHANNEL_1);
  HAL_TIM_IC_Start(&htim2, TIM_CHANNEL_2);
  HAL_TIM_PWM_Start_IT(&htim4, TIM_CHANNEL_1);
  printf("Enable Accelerometer Sensor\n");
  __HAL_SPI_ENABLE(&hspi1);
  LIS3DSH_Init();
  printf("Start Screen Updater\n");
  HAL_TIM_Base_Start_IT(&htim7);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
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
  htim7.Init.Period = 999;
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
