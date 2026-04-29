/* USER CODE BEGIN Header */
/*
 * Copyright (c) 2006-2026, LCKFB Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-04-29     LCKFB-YZH    the first version
 */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#if defined(__GNUC__) && !defined(__ARMCC_VERSION)
#define RETARGET_ENABLE 1
#include "retarget.h"
#else
#define RETARGET_ENABLE 0
#endif

#include <stdint.h>
#include <stdio.h>

#define LOG_TAG "MAIN"
#include "lckfb_log_port.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef struct
{
    uint8_t stable_pressed;
    uint8_t last_raw_pressed;
    uint8_t long_reported;
    uint32_t last_change_tick;
    uint32_t pressed_tick;
    uint32_t click_count;
} ec11_button_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define EC11_COUNTER_CENTER        32768U
#define EC11_COUNTS_PER_STEP       1
#define EC11_SCAN_PERIOD_MS        5U
#define EC11_BUTTON_DEBOUNCE_MS    20U
#define EC11_BUTTON_LONG_PRESS_MS  800U
#define EC11_LED_TOGGLE_PERIOD_MS  500U

/* 如果旋转方向和实际手感相反，把这里改成 1 即可。 */
#define EC11_REVERSE_DIRECTION     0
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
TIM_HandleTypeDef htim4;
UART_HandleTypeDef huart1;

/* USER CODE BEGIN PV */
static int32_t g_ec11_position;
static int32_t g_ec11_sub_count;
static uint16_t g_ec11_last_counter = EC11_COUNTER_CENTER;
static ec11_button_t g_ec11_button;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM4_Init(void);
static void MX_USART1_UART_Init(void);
/* USER CODE BEGIN PFP */
static void ec11_encoder_start(void);
static void ec11_encoder_scan(void);
static void ec11_button_scan(uint32_t now_tick);
static uint8_t ec11_button_is_pressed(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static void ec11_encoder_start(void)
{
    __HAL_TIM_SET_COUNTER(&htim4, EC11_COUNTER_CENTER);
    g_ec11_last_counter = EC11_COUNTER_CENTER;
    g_ec11_position = 0;
    g_ec11_sub_count = 0;

    if (HAL_TIM_Encoder_Start(&htim4, TIM_CHANNEL_ALL) != HAL_OK)
    {
        Error_Handler();
    }
}

static void ec11_encoder_scan(void)
{
    uint16_t counter;
    int16_t diff;

    counter = (uint16_t)__HAL_TIM_GET_COUNTER(&htim4);
    diff = (int16_t)(counter - g_ec11_last_counter);
    if (diff == 0)
    {
        return;
    }

    g_ec11_last_counter = counter;

#if EC11_REVERSE_DIRECTION
    diff = (int16_t)(-diff);
#endif

    g_ec11_sub_count += diff;
    while (g_ec11_sub_count >= EC11_COUNTS_PER_STEP)
    {
        g_ec11_sub_count -= EC11_COUNTS_PER_STEP;
        g_ec11_position++;
        LOG_INFO("EC11 CW  position:%ld", (long)g_ec11_position);
    }

    while (g_ec11_sub_count <= -EC11_COUNTS_PER_STEP)
    {
        g_ec11_sub_count += EC11_COUNTS_PER_STEP;
        g_ec11_position--;
        LOG_INFO("EC11 CCW position:%ld", (long)g_ec11_position);
    }
}

static uint8_t ec11_button_is_pressed(void)
{
    return (HAL_GPIO_ReadPin(EC11_KEY_GPIO_Port, EC11_KEY_Pin) == GPIO_PIN_SET) ? 1U : 0U;
}

static void ec11_button_scan(uint32_t now_tick)
{
    uint8_t raw_pressed;

    raw_pressed = ec11_button_is_pressed();
    if (raw_pressed != g_ec11_button.last_raw_pressed)
    {
        g_ec11_button.last_raw_pressed = raw_pressed;
        g_ec11_button.last_change_tick = now_tick;
    }

    if ((now_tick - g_ec11_button.last_change_tick) < EC11_BUTTON_DEBOUNCE_MS)
    {
        return;
    }

    if (raw_pressed != g_ec11_button.stable_pressed)
    {
        g_ec11_button.stable_pressed = raw_pressed;
        if (raw_pressed != 0U)
        {
            g_ec11_button.pressed_tick = now_tick;
            g_ec11_button.long_reported = 0U;
            LOG_INFO("EC11 button pressed");
        }
        else
        {
            if (g_ec11_button.long_reported == 0U)
            {
                g_ec11_button.click_count++;
                LOG_INFO("EC11 button click:%lu", (unsigned long)g_ec11_button.click_count);
            }
            LOG_INFO("EC11 button released");
        }
    }

    if ((g_ec11_button.stable_pressed != 0U) &&
        (g_ec11_button.long_reported == 0U) &&
        ((now_tick - g_ec11_button.pressed_tick) >= EC11_BUTTON_LONG_PRESS_MS))
    {
        g_ec11_button.long_reported = 1U;
        LOG_INFO("EC11 button long press");
    }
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
  MX_TIM4_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
#if RETARGET_ENABLE
  retarget_init(&huart1);
#endif
  log_port_init();
  ec11_encoder_start();

  LOG_INFO("Skystar EC11 encoder demo");
  LOG_INFO("PD12=TIM4_CH1(A), PD13=TIM4_CH2(B), PC13=button");
  LOG_INFO("TIM4 encoder mode: TI1 and TI2, x4 count output");
  LOG_INFO("EC11 button active level: high");
  LOG_INFO("Please keep SW7 BIT6 on EC11 side before running");
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    uint32_t now_tick;
    static uint32_t last_scan_tick = 0U;
    static uint32_t last_led_tick = 0U;

    now_tick = HAL_GetTick();
    if ((now_tick - last_scan_tick) >= EC11_SCAN_PERIOD_MS)
    {
        last_scan_tick = now_tick;
        ec11_encoder_scan();
        ec11_button_scan(now_tick);
    }

    if ((now_tick - last_led_tick) >= EC11_LED_TOGGLE_PERIOD_MS)
    {
        last_led_tick = now_tick;
        HAL_GPIO_TogglePin(CORE_LED_GPIO_Port, CORE_LED_Pin);
    }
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
  * @brief TIM4 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM4_Init(void)
{
  TIM_Encoder_InitTypeDef sConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  htim4.Instance = TIM4;
  htim4.Init.Prescaler = 0;
  htim4.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim4.Init.Period = 65535;
  htim4.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim4.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  sConfig.EncoderMode = TIM_ENCODERMODE_TI12;
  sConfig.IC1Polarity = TIM_ICPOLARITY_RISING;
  sConfig.IC1Selection = TIM_ICSELECTION_DIRECTTI;
  sConfig.IC1Prescaler = TIM_ICPSC_DIV1;
  sConfig.IC1Filter = 10;
  sConfig.IC2Polarity = TIM_ICPOLARITY_RISING;
  sConfig.IC2Selection = TIM_ICSELECTION_DIRECTTI;
  sConfig.IC2Prescaler = TIM_ICPSC_DIV1;
  sConfig.IC2Filter = 10;
  if (HAL_TIM_Encoder_Init(&htim4, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim4, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(CORE_LED_GPIO_Port, CORE_LED_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : CORE_LED_Pin */
  GPIO_InitStruct.Pin = CORE_LED_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(CORE_LED_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : EC11_KEY_Pin */
  GPIO_InitStruct.Pin = EC11_KEY_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(EC11_KEY_GPIO_Port, &GPIO_InitStruct);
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
  (void)file;
  (void)line;
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
