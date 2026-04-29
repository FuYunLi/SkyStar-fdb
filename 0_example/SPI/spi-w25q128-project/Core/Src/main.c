/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : W25Q128 SPI2 example for SkyStar foundation board
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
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
#if defined(__GNUC__) && !defined(__ARMCC_VERSION)
#define RETARGET_ENABLE 1
#include "retarget.h"
#else
#define RETARGET_ENABLE 0
#endif

#include <stdbool.h>
#include <string.h>

#include "w25q128.h"

#define LOG_TAG "MAIN"
#include "lckfb_log_port.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef struct
{
    uint32_t magic;
    uint32_t count;
    uint32_t count_inv;
    uint32_t reserved;
} BootCounterRecord;

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define FLASH_TEST_ADDRESS       (W25Q128_FLASH_SIZE - W25Q128_SECTOR_SIZE)
#define FLASH_TEST_LENGTH        W25Q128_PAGE_SIZE
#define BOOT_COUNTER_ADDRESS     (W25Q128_FLASH_SIZE - (2U * W25Q128_SECTOR_SIZE))
#define BOOT_COUNTER_MAGIC       0x424F4F54UL
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
SPI_HandleTypeDef hspi2;
UART_HandleTypeDef huart1;

/* USER CODE BEGIN PV */
static W25Q128_HandleTypeDef g_flash;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_SPI2_Init(void);
static void MX_USART1_UART_Init(void);
/* USER CODE BEGIN PFP */
static void BootCounter_Demo(void);
static void W25Q128_Demo(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static void BootCounter_Demo(void)
{
    W25Q128_StatusTypeDef status;
    BootCounterRecord record;
    BootCounterRecord new_record;
    uint32_t pulse_count;

    memset(&record, 0x00, sizeof(record));
    status = W25Q128_Read(&g_flash, BOOT_COUNTER_ADDRESS, (uint8_t *)&record, sizeof(record));
    if (status != W25Q128_OK)
    {
        LOG_ERROR("Boot counter read failed: %s", W25Q128_StatusString(status));
        return;
    }

    if ((record.magic != BOOT_COUNTER_MAGIC) || (record.count_inv != ~record.count))
    {
        record.count = 0U;
        LOG_WARN("Boot counter area not initialized, reset to 0");
    }

    new_record.magic = BOOT_COUNTER_MAGIC;
    new_record.count = record.count + 1U;
    new_record.count_inv = ~new_record.count;
    new_record.reserved = 0xFFFFFFFFU;

    status = W25Q128_EraseSector(&g_flash, BOOT_COUNTER_ADDRESS);
    if (status != W25Q128_OK)
    {
        LOG_ERROR("Boot counter erase failed: %s", W25Q128_StatusString(status));
        return;
    }

    status = W25Q128_Write(&g_flash, BOOT_COUNTER_ADDRESS, (const uint8_t *)&new_record, sizeof(new_record));
    if (status != W25Q128_OK)
    {
        LOG_ERROR("Boot counter write failed: %s", W25Q128_StatusString(status));
        return;
    }

    memset(&record, 0x00, sizeof(record));
    status = W25Q128_Read(&g_flash, BOOT_COUNTER_ADDRESS, (uint8_t *)&record, sizeof(record));
    if (status != W25Q128_OK)
    {
        LOG_ERROR("Boot counter verify read failed: %s", W25Q128_StatusString(status));
        return;
    }

    if ((record.magic != BOOT_COUNTER_MAGIC) || (record.count != new_record.count) || (record.count_inv != ~record.count))
    {
        LOG_ERROR("Boot counter verify failed");
        return;
    }

    LOG_INFO("Power-on count: %lu", (unsigned long)record.count);

    pulse_count = (record.count % 8U) + 1U;
    for (uint32_t i = 0U; i < pulse_count; i++)
    {
        HAL_GPIO_WritePin(CORE_LED_GPIO_Port, CORE_LED_Pin, GPIO_PIN_SET);
        HAL_Delay(80U);
        HAL_GPIO_WritePin(CORE_LED_GPIO_Port, CORE_LED_Pin, GPIO_PIN_RESET);
        HAL_Delay(80U);
    }
}

static void W25Q128_Demo(void)
{
    uint32_t jedec_id = 0U;
    W25Q128_StatusTypeDef status;
    static uint8_t write_buffer[FLASH_TEST_LENGTH];
    static uint8_t read_buffer[FLASH_TEST_LENGTH];
    bool erased = true;

    W25Q128_Init(&g_flash, &hspi2, SPI_FLASH_CS_GPIO_Port, SPI_FLASH_CS_Pin);

    status = W25Q128_ReadJedecId(&g_flash, &jedec_id);
    if (status != W25Q128_OK)
    {
        LOG_ERROR("Read JEDEC ID failed: %s", W25Q128_StatusString(status));
        return;
    }

    LOG_INFO("JEDEC ID: 0x%06lX", (unsigned long)jedec_id);
    if (jedec_id != W25Q128_JEDEC_ID_WINBOND)
    {
        LOG_WARN("Unexpected JEDEC ID, expected 0x%06lX", (unsigned long)W25Q128_JEDEC_ID_WINBOND);
    }

    BootCounter_Demo();

    LOG_WARN("Erase test sector at 0x%06lX", (unsigned long)FLASH_TEST_ADDRESS);
    status = W25Q128_EraseSector(&g_flash, FLASH_TEST_ADDRESS);
    if (status != W25Q128_OK)
    {
        LOG_ERROR("Sector erase failed: %s", W25Q128_StatusString(status));
        return;
    }

    memset(read_buffer, 0x00, sizeof(read_buffer));
    status = W25Q128_Read(&g_flash, FLASH_TEST_ADDRESS, read_buffer, sizeof(read_buffer));
    if (status != W25Q128_OK)
    {
        LOG_ERROR("Read after erase failed: %s", W25Q128_StatusString(status));
        return;
    }

    for (uint32_t i = 0U; i < sizeof(read_buffer); i++)
    {
        if (read_buffer[i] != 0xFFU)
        {
            erased = false;
            break;
        }
    }

    if (!erased)
    {
        LOG_WARN("Sector is not all 0xFF after erase");
    }

    for (uint32_t i = 0U; i < sizeof(write_buffer); i++)
    {
        write_buffer[i] = (uint8_t)(0xA5U ^ i);
    }

    status = W25Q128_Write(&g_flash, FLASH_TEST_ADDRESS, write_buffer, sizeof(write_buffer));
    if (status != W25Q128_OK)
    {
        LOG_ERROR("Page program failed: %s", W25Q128_StatusString(status));
        return;
    }

    memset(read_buffer, 0x00, sizeof(read_buffer));
    status = W25Q128_Read(&g_flash, FLASH_TEST_ADDRESS, read_buffer, sizeof(read_buffer));
    if (status != W25Q128_OK)
    {
        LOG_ERROR("Read back failed: %s", W25Q128_StatusString(status));
        return;
    }

    if (memcmp(write_buffer, read_buffer, sizeof(write_buffer)) == 0)
    {
        LOG_INFO("W25Q128 write/read verify passed, %u bytes", (unsigned int)sizeof(write_buffer));
    }
    else
    {
        LOG_ERROR("W25Q128 verify failed");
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
  RetargetInit(&huart1);
#endif

  log_port_init();
  log_set_filter(LOG_LVL_DEBUG);

  LOG_INFO("SkyStar W25Q128 SPI2 example");
  LOG_INFO("SPI2 pins: PB10=SCK, PC2=MISO, PC3=MOSI, PE4=CS");
  LOG_WARN("Manual switch required: set SW7 BIT3 to OFF/SPI2");

  W25Q128_Demo();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    HAL_GPIO_TogglePin(CORE_LED_GPIO_Port, CORE_LED_Pin);
    HAL_Delay(1000U);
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
  hspi2.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi2.Init.CLKPhase = SPI_PHASE_1EDGE;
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
