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
#include "usart.h"
#include "spi.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define SPI_TIMEOUT ((uint32_t)100) // ms
#define CS1_EN  // 센서 1 초기화 사용 (끄려면 이 줄을 주석 처리)
#define CS2_EN  // 센서 2 초기화 사용 (끄려면 이 줄을 주석 처리)
#define CS1 0   // 센서 1 번호 (PA4)
#define CS2 1   // 센서 2 번호 (PC4)
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
static const uint8_t BMP_RST[2] = {0xE0 & 0x7F, 0xB6};  // 주소(쓰기), 값
static const uint8_t BMP_RST_SIZE = sizeof(BMP_RST);

static const uint8_t BMP_CTRL_MEAS[2] = {0xF4 & 0x7F, 0x2B};  // 온도 x1, 기압 x2, Normal
static const uint8_t BMP_CTRL_MEAS_SIZE = sizeof(BMP_CTRL_MEAS);


static const uint8_t BMP_PRESS = 0xF7; // 기압 시작 주소 (여기서부터 6바이트를 읽으면 온도까지 포함)
static const uint8_t BMP_TEMP  = 0xFA; // 온도 시작 주소 (지금은 사용 안 함)

static int32_t CS1_press = 0;
static int32_t CS1_temp = 0;

static int32_t CS2_press = 0;
static int32_t CS2_temp = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
__attribute__((unused)) static void BMP_Init();
__attribute__((unused)) static void get_BMP(int32_t *press, int32_t *temp, uint8_t CS_num);

__attribute__((unused)) static void sel_CS(uint8_t CS_num);
__attribute__((unused)) static void desel_CS(uint8_t CS_num);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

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
  MX_LPUART1_UART_Init();
  MX_SPI1_Init();
  /* USER CODE BEGIN 2 */
  BMP_Init();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    get_BMP(&CS1_press, &CS1_temp, CS1);  // raw 값 읽기 (보정 전)
    get_BMP(&CS2_press, &CS2_temp, CS2);  // raw 값 읽기 (보정 전)
    HAL_Delay(500);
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
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1_BOOST);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV6;
  RCC_OscInitStruct.PLL.PLLN = 85;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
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
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
/**
 * @brief  BMP280 초기화: 리셋 후 Normal 모드로 측정 시작
 * @note   MX_SPI1_Init() 다음에 호출할 것
 * @note   CS1_EN, CS2_EN이 정의된 센서만 초기화함
 */
static void BMP_Init()
{
#ifdef CS1_EN
	/* 1. 소프트 리셋 (0xE0 <- 0xB6): 이전 설정을 모두 초기화 */
	sel_CS(CS1);
	HAL_SPI_Transmit(&hspi1, BMP_RST, BMP_RST_SIZE, SPI_TIMEOUT);
	desel_CS(CS1);

	HAL_Delay(10);  // 리셋 완료 대기 (데이터시트 최대 2ms)

	/* 2. 측정 시작 (0xF4 <- 0x2B): 온도 x1, 기압 x2, Normal 모드 */
	sel_CS(CS1);
	HAL_SPI_Transmit(&hspi1, BMP_CTRL_MEAS, BMP_CTRL_MEAS_SIZE, SPI_TIMEOUT);
	desel_CS(CS1);

	HAL_Delay(10);  // 첫 측정 완료 대기 (데이터시트 최대 8.7ms)
#endif

#ifdef CS2_EN
	/* 1. 소프트 리셋 (0xE0 <- 0xB6): 이전 설정을 모두 초기화 */
	sel_CS(CS2);
	HAL_SPI_Transmit(&hspi1, BMP_RST, BMP_RST_SIZE, SPI_TIMEOUT);
	desel_CS(CS2);

	HAL_Delay(10);  // 리셋 완료 대기 (데이터시트 최대 2ms)

	/* 2. 측정 시작 (0xF4 <- 0x2B): 온도 x1, 기압 x2, Normal 모드 */
	sel_CS(CS2);
	HAL_SPI_Transmit(&hspi1, BMP_CTRL_MEAS, BMP_CTRL_MEAS_SIZE, SPI_TIMEOUT);
	desel_CS(CS2);

	HAL_Delay(10);  // 첫 측정 완료 대기 (데이터시트 최대 8.7ms)
#endif
}

/**
 * @brief  BMP280 기압, 온도 raw 값(20비트) 읽기
 * @param  press  기압 raw 값을 저장할 변수의 주소
 * @param  temp   온도 raw 값을 저장할 변수의 주소
 * @param  CS_num 읽을 센서 (CS1 또는 CS2)
 * @note   보정 전 값이라 아직 Pa, ℃가 아님
 */
static void get_BMP(int32_t *press, int32_t *temp, uint8_t CS_num)
{
	uint8_t BMP_buf[6];
	int32_t p = 0;
	int32_t t = 0;

	/* 0xF7부터 6바이트 연속 읽기: 기압 3 + 온도 3 (끝날 때까지 CS Low 유지) */
	sel_CS(CS_num);
	HAL_SPI_Transmit(&hspi1, &BMP_PRESS, 1, SPI_TIMEOUT);
	HAL_SPI_Receive(&hspi1, BMP_buf, sizeof(BMP_buf), SPI_TIMEOUT);
	desel_CS(CS_num);

	/* MSB부터 8비트씩 밀어 넣기 */
	for (int i = 0; i < 3; i++)
	{
		p = (p << 8) | BMP_buf[i];
		t = (t << 8) | BMP_buf[i + 3];
	}

	/* 24비트 -> 20비트 (XLSB 아래 4비트 버리기) */
	*press = p >> 4;
	*temp  = t >> 4;
}

/**
 * @brief  센서 선택: CS를 Low로 내려 통신 시작
 * @param  CS_num 선택할 센서 (CS1: PA4, CS2: PC4)
 * @note   통신이 끝나면 같은 번호로 desel_CS()를 호출할 것
 * @note   CS1, CS2가 아닌 값이면 Error_Handler()에서 멈춤
 */
static void sel_CS(uint8_t CS_num)
{
	if (CS_num == CS1)
	{
		HAL_GPIO_WritePin(CS1_GPIO_Port, CS1_Pin, GPIO_PIN_RESET);
	}
	else if (CS_num == CS2)
	{
		HAL_GPIO_WritePin(CS2_GPIO_Port, CS2_Pin, GPIO_PIN_RESET);
	}
	else
	{
		Error_Handler();
	}
}

/**
 * @brief  센서 선택 해제: CS를 High로 올려 통신 종료
 * @param  CS_num 해제할 센서 (CS1: PA4, CS2: PC4)
 * @note   CS1, CS2가 아닌 값이면 Error_Handler()에서 멈춤
 */
static void desel_CS(uint8_t CS_num)
{
	if (CS_num == CS1)
	{
		HAL_GPIO_WritePin(CS1_GPIO_Port, CS1_Pin, GPIO_PIN_SET);
	}
	else if (CS_num == CS2)
	{
		HAL_GPIO_WritePin(CS2_GPIO_Port, CS2_Pin, GPIO_PIN_SET);
	}
	else
	{
		Error_Handler();
	}
}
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
#ifdef USE_FULL_ASSERT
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
