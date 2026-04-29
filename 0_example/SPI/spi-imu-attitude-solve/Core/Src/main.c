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

#include <stdbool.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "icm42688.h"
#include "Fusion.h"

#define LOG_TAG "MAIN"
#include "lckfb_log_port.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define FIXED_SCALE_2_DECIMAL    100
#define FIXED_SCALE_4_DECIMAL    10000
#define GYRO_CALIB_SAMPLE_COUNT  500U
#define GYRO_CALIB_SAMPLE_DELAY  2U
#define GYRO_CALIB_STILL_LIMIT   15.0f
#define IMU_TIMER_INPUT_CLOCK_HZ 84000000U
#define IMU_TIMER_COUNTER_HZ     500000U
#define IMU_SAMPLE_RATE_HZ       500U
#define VOFA_PRINT_PERIOD_MS     50U
#define VOFA_LINE_BUFFER_SIZE    160U
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
SPI_HandleTypeDef hspi2;

TIM_HandleTypeDef htim2;

UART_HandleTypeDef huart1;

/* USER CODE BEGIN PV */
static icm42688_device_t g_imu;
static volatile uint8_t g_imu_sample_ready;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_SPI2_Init(void);
static void MX_TIM2_Init(void);
/* USER CODE BEGIN PFP */
static void attitude_solve_demo(void);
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

static float float_abs(float value)
{
    return (value < 0.0f) ? -value : value;
}

static uint8_t imu_sample_take_ready(void)
{
    uint8_t ready;

    __disable_irq();
    ready = g_imu_sample_ready;
    g_imu_sample_ready = 0U;
    __enable_irq();

    return ready;
}

static void uart_write_string(const char *str)
{
    if (str == NULL)
    {
        return;
    }

    (void)HAL_UART_Transmit(&huart1,
                            (uint8_t *)str,
                            (uint16_t)strlen(str),
                            HAL_MAX_DELAY);
}

static void append_format(char **buffer, int32_t *remain, const char *fmt, ...)
{
    int ret;
    va_list args;

    if ((buffer == NULL) || (*buffer == NULL) || (remain == NULL) || (*remain <= 0))
    {
        return;
    }

    va_start(args, fmt);
    ret = vsnprintf(*buffer, (size_t)*remain, fmt, args);
    va_end(args);

    if (ret <= 0)
    {
        return;
    }

    if (ret >= *remain)
    {
        *buffer += *remain - 1;
        *remain = 1;
        return;
    }

    *buffer += ret;
    *remain -= ret;
}

static void append_fixed_value(char **buffer,
                               int32_t *remain,
                               float value,
                               int32_t scale,
                               uint8_t width)
{
    const char *sign;
    int32_t integer;
    int32_t fraction;

    float_to_fixed_parts(value, scale, &sign, &integer, &fraction);

    append_format(buffer,
                  remain,
                  "%s%ld.%0*ld",
                  sign,
                  (long)integer,
                  (int)width,
                  (long)fraction);
}

static void vofa_print_attitude(const FusionEuler *euler,
                                const FusionQuaternion *quaternion,
                                float temp_c)
{
    char line[VOFA_LINE_BUFFER_SIZE];
    char *p = line;
    int32_t remain = (int32_t)sizeof(line);

    append_format(&p, &remain, "channels:");
    append_fixed_value(&p, &remain, euler->angle.roll, FIXED_SCALE_2_DECIMAL, 2U);
    append_format(&p, &remain, ",");
    append_fixed_value(&p, &remain, euler->angle.pitch, FIXED_SCALE_2_DECIMAL, 2U);
    append_format(&p, &remain, ",");
    append_fixed_value(&p, &remain, euler->angle.yaw, FIXED_SCALE_2_DECIMAL, 2U);
    append_format(&p, &remain, ",");
    append_fixed_value(&p, &remain, quaternion->element.w, FIXED_SCALE_4_DECIMAL, 4U);
    append_format(&p, &remain, ",");
    append_fixed_value(&p, &remain, quaternion->element.x, FIXED_SCALE_4_DECIMAL, 4U);
    append_format(&p, &remain, ",");
    append_fixed_value(&p, &remain, quaternion->element.y, FIXED_SCALE_4_DECIMAL, 4U);
    append_format(&p, &remain, ",");
    append_fixed_value(&p, &remain, quaternion->element.z, FIXED_SCALE_4_DECIMAL, 4U);
    append_format(&p, &remain, ",");
    append_fixed_value(&p, &remain, temp_c, FIXED_SCALE_2_DECIMAL, 2U);
    append_format(&p, &remain, "\n");

    uart_write_string(line);
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM2)
    {
        g_imu_sample_ready = 1U;
    }
}

static void log_gyro_bias(float gyro_bias_dps[3])
{
    const char *sign[3];
    int32_t integer[3];
    int32_t fraction[3];
    uint8_t i;

    for (i = 0U; i < 3U; i++)
    {
        float_to_fixed_parts(gyro_bias_dps[i],
                             FIXED_SCALE_2_DECIMAL,
                             &sign[i],
                             &integer[i],
                             &fraction[i]);
    }

    LOG_INFO("Gyro bias X:%s%ld.%02ld Y:%s%ld.%02ld Z:%s%ld.%02ld dps",
             sign[0],
             (long)integer[0],
             (long)fraction[0],
             sign[1],
             (long)integer[1],
             (long)fraction[1],
             sign[2],
             (long)integer[2],
             (long)fraction[2]);
}

static icm42688_status_t calibrate_gyro_bias(float gyro_bias_dps[3])
{
    icm42688_status_t status;
    float accel_g[3];
    float gyro_dps[3];
    float temp_c;
    float gyro_sum[3];
    float max_gyro_dps;
    uint16_t sample;
    uint8_t i;

    LOG_WARN("Keep the board still, gyro calibration start");

    while (1)
    {
        gyro_sum[0] = 0.0f;
        gyro_sum[1] = 0.0f;
        gyro_sum[2] = 0.0f;
        max_gyro_dps = 0.0f;

        for (sample = 0U; sample < GYRO_CALIB_SAMPLE_COUNT; sample++)
        {
            status = icm42688_read_scaled(&g_imu, accel_g, gyro_dps, &temp_c);
            if (status != ICM42688_OK)
            {
                return status;
            }

            for (i = 0U; i < 3U; i++)
            {
                float abs_gyro = float_abs(gyro_dps[i]);

                gyro_sum[i] += gyro_dps[i];
                if (abs_gyro > max_gyro_dps)
                {
                    max_gyro_dps = abs_gyro;
                }
            }

            HAL_Delay(GYRO_CALIB_SAMPLE_DELAY);
        }

        if (max_gyro_dps <= GYRO_CALIB_STILL_LIMIT)
        {
            break;
        }

        LOG_WARN("Board moved during gyro calibration, retry");
    }

    for (i = 0U; i < 3U; i++)
    {
        gyro_bias_dps[i] = gyro_sum[i] / (float)GYRO_CALIB_SAMPLE_COUNT;
    }

    log_gyro_bias(gyro_bias_dps);
    LOG_INFO("Gyro calibration done");

    return ICM42688_OK;
}

static void attitude_solve_demo(void)
{
    icm42688_status_t status;
    FusionAhrs ahrs;
    FusionAhrsSettings settings;
    uint32_t last_print_tick = 0U;
    float accel_g[3];
    float gyro_dps[3];
    float gyro_bias_dps[3] = {0.0f, 0.0f, 0.0f};
    float temp_c = 0.0f;

    icm42688_init_handle(&g_imu, &hspi2, SPI_IMU_CS_GPIO_Port, SPI_IMU_CS_Pin);
    status = icm42688_init(&g_imu);
    if (status != ICM42688_OK)
    {
        LOG_ERROR("ICM42688 init failed: %s", icm42688_status_string(status));
        return;
    }

    (void)icm42688_set_accel_config(&g_imu, ICM42688_ACCEL_FSR_4G, ICM42688_ODR_500HZ);
    (void)icm42688_set_gyro_config(&g_imu, ICM42688_GYRO_FSR_1000DPS, ICM42688_ODR_500HZ);

    status = calibrate_gyro_bias(gyro_bias_dps);
    if (status != ICM42688_OK)
    {
        LOG_ERROR("Gyro calibration failed: %s", icm42688_status_string(status));
        return;
    }

    FusionAhrsInitialise(&ahrs);
    settings = fusionAhrsDefaultSettings;
    settings.convention = FusionConventionNwu;
    settings.gain = 0.5f;
    settings.gyroscopeRange = 1000.0f;
    settings.accelerationRejection = 10.0f;
    settings.magneticRejection = 0.0f;
    settings.recoveryTriggerPeriod = 500U;
    FusionAhrsSetSettings(&ahrs, &settings);

    g_imu_sample_ready = 0U;
    if (HAL_TIM_Base_Start_IT(&htim2) != HAL_OK)
    {
        LOG_ERROR("TIM2 start failed");
        return;
    }

    LOG_INFO("Fusion attitude solve started (no magnetometer)");

    while (1)
    {
        if (imu_sample_take_ready() != 0U)
        {
            float delta_time_s = 1.0f / (float)IMU_SAMPLE_RATE_HZ;
            uint32_t now = HAL_GetTick();

            status = icm42688_read_scaled(&g_imu, accel_g, gyro_dps, &temp_c);
            if (status == ICM42688_OK)
            {
                uint8_t i;

                for (i = 0U; i < 3U; i++)
                {
                    gyro_dps[i] -= gyro_bias_dps[i];
                }

                const FusionVector gyroscope = {.axis = {.x = gyro_dps[0], .y = gyro_dps[1], .z = gyro_dps[2]}};
                const FusionVector accelerometer = {.axis = {.x = accel_g[0], .y = accel_g[1], .z = accel_g[2]}};

                /* 只有六轴数据时，使用无磁力计更新接口。 */
                FusionAhrsUpdateNoMagnetometer(&ahrs, gyroscope, accelerometer, delta_time_s);

                if ((now - last_print_tick) >= VOFA_PRINT_PERIOD_MS)
                {
                    const FusionQuaternion quaternion = FusionAhrsGetQuaternion(&ahrs);
                    const FusionEuler euler = FusionQuaternionToEuler(quaternion);

                    last_print_tick = now;
                    vofa_print_attitude(&euler, &quaternion, temp_c);
                }
            }
            else
            {
                LOG_WARN("ICM42688 read failed: %s", icm42688_status_string(status));
            }

            HAL_GPIO_TogglePin(CORE_LED_GPIO_Port, CORE_LED_Pin);
        }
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
  MX_TIM2_Init();
  /* USER CODE BEGIN 2 */
#if RETARGET_ENABLE
  retarget_init(&huart1);
#endif

  log_port_init();
  log_set_filter(LOG_LVL_DEBUG);

  LOG_INFO("SkyStar ICM-42688 attitude solve example (Fusion)");
  LOG_INFO("SPI2 pins: PB10=SCK, PC2=MISO, PC3=MOSI, PE7=ICM42688_CS");
  LOG_WARN("Manual switch required: set SW7 BIT3 to OFF/SPI2");

  attitude_solve_demo();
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
  * @brief SPI2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI2_Init(void)
{

  /* USER CODE BEGIN SPI2_Init 0 */

  /* USER CODE END SPI2_Init 0 */

  /* USER CODE BEGIN SPI2_Init 1 */

  /* USER CODE END SPI2_Init 1 */
  /* SPI2 parameter configuration*/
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
  /* USER CODE BEGIN SPI2_Init 2 */

  /* USER CODE END SPI2_Init 2 */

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

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 167;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 999;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */

}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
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
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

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
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOE, SPI_FLASH_CS_Pin|SPI_IMU_CS_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(CORE_LED_GPIO_Port, CORE_LED_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pins : SPI_FLASH_CS_Pin SPI_IMU_CS_Pin */
  GPIO_InitStruct.Pin = SPI_FLASH_CS_Pin|SPI_IMU_CS_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /*Configure GPIO pin : CORE_LED_Pin */
  GPIO_InitStruct.Pin = CORE_LED_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(CORE_LED_GPIO_Port, &GPIO_InitStruct);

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
