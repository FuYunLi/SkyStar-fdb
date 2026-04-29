/* USER CODE BEGIN Header */
/*
 * Copyright (c) 2006-2026, LCKFB Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-04-28     LCKFB-YZH    the first version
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
#include <string.h>

#include "icm42688.h"

#define LOG_TAG "MAIN"
#include "lckfb_log_port.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define FIXED_SCALE_2_DECIMAL 100
#define FIXED_SCALE_3_DECIMAL 1000
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
SPI_HandleTypeDef hspi2;
UART_HandleTypeDef huart1;

/* USER CODE BEGIN PV */
static icm42688_device_t g_imu;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_SPI2_Init(void);
static void MX_USART1_UART_Init(void);
/* USER CODE BEGIN PFP */
static void icm42688_demo(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static void float_to_fixed_parts(float value,
                                 int32_t scale,
                                 const char **sign,
                                 int32_t *integer,
                                 int32_t *fraction)
{
    float abs_value;
    int32_t scaled;

    if (value < 0.0f)
    {
        *sign = "-";
        abs_value = -value;
    }
    else
    {
        *sign = "";
        abs_value = value;
    }

    scaled = (int32_t)((abs_value * (float)scale) + 0.5f);
    *integer = scaled / scale;
    *fraction = scaled % scale;
}

static void icm42688_demo(void)
{
    icm42688_status_t status;
    int16_t accel_raw[3];
    int16_t gyro_raw[3];
    int16_t temp_raw;
    float accel_g[3];
    float gyro_dps[3];
    float temp_c;
    uint32_t last_print_tick = 0U;

    icm42688_init_handle(&g_imu, &hspi2, SPI_IMU_CS_GPIO_Port, SPI_IMU_CS_Pin);
    status = icm42688_init(&g_imu);
    if (status != ICM42688_OK)
    {
        LOG_ERROR("ICM42688 init failed: %s", icm42688_status_string(status));
        return;
    }

    (void)icm42688_set_accel_config(&g_imu, ICM42688_ACCEL_FSR_2G, ICM42688_ODR_200HZ);
    (void)icm42688_set_gyro_config(&g_imu, ICM42688_GYRO_FSR_250DPS, ICM42688_ODR_200HZ);
    LOG_INFO("ICM42688 init OK, accel=2g gyro=250dps odr=200Hz");

    while (1)
    {
        status = icm42688_read_raw(&g_imu, accel_raw, gyro_raw, &temp_raw);
        if (status == ICM42688_OK)
        {
            status = icm42688_read_scaled(&g_imu, accel_g, gyro_dps, &temp_c);
        }

        if (status == ICM42688_OK)
        {
            uint32_t now = HAL_GetTick();
            if ((now - last_print_tick) >= 100U)
            {
                const char *temp_sign;
                const char *accel_sign[3];
                const char *gyro_sign[3];
                int32_t temp_int;
                int32_t temp_frac;
                int32_t accel_int[3];
                int32_t accel_frac[3];
                int32_t gyro_int[3];
                int32_t gyro_frac[3];
                uint8_t i;

                last_print_tick = now;
                float_to_fixed_parts(temp_c, FIXED_SCALE_2_DECIMAL, &temp_sign, &temp_int, &temp_frac);
                for (i = 0U; i < 3U; i++)
                {
                    float_to_fixed_parts(accel_g[i],
                                         FIXED_SCALE_3_DECIMAL,
                                         &accel_sign[i],
                                         &accel_int[i],
                                         &accel_frac[i]);
                    float_to_fixed_parts(gyro_dps[i],
                                         FIXED_SCALE_2_DECIMAL,
                                         &gyro_sign[i],
                                         &gyro_int[i],
                                         &gyro_frac[i]);
                }

                LOG_INFO("RAW T:%d AX:%d AY:%d AZ:%d GX:%d GY:%d GZ:%d",
                         (int)temp_raw,
                         (int)accel_raw[0],
                         (int)accel_raw[1],
                         (int)accel_raw[2],
                         (int)gyro_raw[0],
                         (int)gyro_raw[1],
                         (int)gyro_raw[2]);
                LOG_INFO("PHY T:%s%ld.%02ldC A:[%s%ld.%03ld %s%ld.%03ld %s%ld.%03ld]g G:[%s%ld.%02ld %s%ld.%02ld %s%ld.%02ld]dps",
                         temp_sign,
                         (long)temp_int,
                         (long)temp_frac,
                         accel_sign[0],
                         (long)accel_int[0],
                         (long)accel_frac[0],
                         accel_sign[1],
                         (long)accel_int[1],
                         (long)accel_frac[1],
                         accel_sign[2],
                         (long)accel_int[2],
                         (long)accel_frac[2],
                         gyro_sign[0],
                         (long)gyro_int[0],
                         (long)gyro_frac[0],
                         gyro_sign[1],
                         (long)gyro_int[1],
                         (long)gyro_frac[1],
                         gyro_sign[2],
                         (long)gyro_int[2],
                         (long)gyro_frac[2]);
            }
        }
        else
        {
            LOG_WARN("ICM42688 read failed: %s", icm42688_status_string(status));
            HAL_Delay(100U);
        }

        HAL_GPIO_TogglePin(CORE_LED_GPIO_Port, CORE_LED_Pin);
        HAL_Delay(5U);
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
  MX_USART1_UART_Init();
  MX_SPI2_Init();
  /* USER CODE BEGIN 2 */
#if RETARGET_ENABLE
  retarget_init(&huart1);
#endif

  log_port_init();
  log_set_filter(LOG_LVL_DEBUG);

  LOG_INFO("SkyStar ICM-42688 raw data example");
  LOG_INFO("SPI2 pins: PB10=SCK, PC2=MISO, PC3=MOSI, PE7=ICM42688_CS");
  LOG_WARN("Manual switch required: set SW7 BIT3 to OFF/SPI2");

  icm42688_demo();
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
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                              | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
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
  * @brief SPI2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI2_Init(void)
{
  hspi2.Instance = SPI2;
  hspi2.Init.Mode = SPI_MODE_MASTER;
  hspi2.Init.Direction = SPI_DIRECTION_2LINES;
  hspi2.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi2.Init.CLKPolarity = SPI_POLARITY_HIGH;
  hspi2.Init.CLKPhase = SPI_PHASE_2EDGE;
  hspi2.Init.NSS = SPI_NSS_SOFT;
  hspi2.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
  hspi2.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi2.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi2.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi2.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi2) != HAL_OK)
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
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOE_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(CORE_LED_GPIO_Port, CORE_LED_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOE, SPI_FLASH_CS_Pin | SPI_IMU_CS_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin : CORE_LED_Pin */
  GPIO_InitStruct.Pin = CORE_LED_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(CORE_LED_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : SPI_FLASH_CS_Pin SPI_IMU_CS_Pin */
  GPIO_InitStruct.Pin = SPI_FLASH_CS_Pin | SPI_IMU_CS_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);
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
