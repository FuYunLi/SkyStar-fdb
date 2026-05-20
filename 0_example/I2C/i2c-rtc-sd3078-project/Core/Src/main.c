/*
 * Copyright (c) 2006-2026, LCKFB Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-12     LCKFB-YZH    the first version
 */
#include "main.h"
#include <stdint.h>
#include <string.h>

#if defined(__GNUC__) && !defined(__ARMCC_VERSION)
#define RETARGET_ENABLE 1
#include "retarget.h"
#else
#define RETARGET_ENABLE 0
#endif

#define LOG_TAG "MAIN"
#include "lckfb_log_port.h"
#include "sd3078.h"
#include "soft_i2c.h"

UART_HandleTypeDef huart1;
UART_HandleTypeDef huart3;
ADC_HandleTypeDef hadc1;
TIM_HandleTypeDef htim3;
TIM_HandleTypeDef htim9;
TIM_HandleTypeDef htim13;

void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_USART3_UART_Init(void);
static void MX_ADC1_Init(void);
static void MX_TIM13_Init(void);
static void MX_TIM9_Init(void);
static void MX_TIM3_Init(void);
void HAL_TIM_MspPostInit(TIM_HandleTypeDef *htim);

static void delay_cycles(volatile uint32_t cycles)
{
    while (cycles-- != 0U)
    {
        __NOP();
    }
}

#define SD3078_DEFAULT_YEAR                     2026U
#define SD3078_DEFAULT_MONTH                    5U
#define SD3078_DEFAULT_DAY                      19U
#define SD3078_DEFAULT_WEEKDAY                  2U
#define SD3078_DEFAULT_HOUR                     12U
#define SD3078_DEFAULT_MINUTE                   0U
#define SD3078_DEFAULT_SECOND                   0U
#define SD3078_ENABLE_BACKUP_BATTERY_CHARGE     0U

static void board_common_init(void)
{
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    MX_USART1_UART_Init();
#if RETARGET_ENABLE
    retarget_init(&huart1);
#endif
    log_port_init();
}

static void sd3078_log_status(uint8_t status)
{
    LOG_INFO("RTC status:0x%02X power:%s battery:%s osc:%s",
             (unsigned int)status,
             ((status & SD3078_STATUS_BATTERY_MODE) != 0U) ? "VBAT" : "VDD",
             ((status & SD3078_STATUS_BATTERY_LOW) != 0U) ? "LOW" : "OK",
             ((status & SD3078_STATUS_OSC_STOP) != 0U) ? "STOP" : "RUN");
}

static void sd3078_split_temperature_x10(int16_t temperature_x10, const char **sign, uint16_t *integer, uint16_t *decimal)
{
    int16_t value = temperature_x10;

    if (value < 0)
    {
        *sign = "-";
        value = (int16_t)-value;
    }
    else
    {
        *sign = "";
    }

    *integer = (uint16_t)(value / 10);
    *decimal = (uint16_t)(value % 10);
}

int main(void)
{
    sd3078_config_t rtc_config = {SD3078_ENABLE_BACKUP_BATTERY_CHARGE, SD3078_CHARGE_2K};
    sd3078_time_t now = {0};
    sd3078_time_t default_time = {
        SD3078_DEFAULT_YEAR,
        SD3078_DEFAULT_MONTH,
        SD3078_DEFAULT_DAY,
        SD3078_DEFAULT_WEEKDAY,
        SD3078_DEFAULT_HOUR,
        SD3078_DEFAULT_MINUTE,
        SD3078_DEFAULT_SECOND,
    };
    uint8_t status = 0U;
    uint8_t id[8] = {0};
    int16_t temperature_x10 = 0;
    const char *temperature_sign = "";
    uint16_t temperature_integer = 0U;
    uint16_t temperature_decimal = 0U;
    uint16_t battery_mv = 0U;

    board_common_init();
    soft_i2c_init(&soft_i2c_bus1);
    LOG_INFO("SD3078 RTC demo: software I2C PB6/PB7, address 0x32");
    LOG_INFO("Backup battery charge config: %s", (rtc_config.enable_charge != 0U) ? "enabled" : "disabled");

    if (sd3078_init(&soft_i2c_bus1, &rtc_config) != SD3078_OK)
    {
        LOG_ERROR("SD3078 init failed, check wiring and address");
    }
    else
    {
        if (sd3078_read_id(&soft_i2c_bus1, id) == SD3078_OK)
        {
            LOG_INFO("SD3078 ID: %02X %02X %02X %02X %02X %02X %02X %02X",
                     (unsigned int)id[0],
                     (unsigned int)id[1],
                     (unsigned int)id[2],
                     (unsigned int)id[3],
                     (unsigned int)id[4],
                     (unsigned int)id[5],
                     (unsigned int)id[6],
                     (unsigned int)id[7]);
        }

        if (sd3078_get_status(&soft_i2c_bus1, &status) == SD3078_OK)
        {
            sd3078_log_status(status);
        }

        if ((sd3078_get_time(&soft_i2c_bus1, &now) != SD3078_OK) ||
            ((status & (SD3078_STATUS_RTC_FIRST_POWER_ON | SD3078_STATUS_OSC_STOP)) != 0U))
        {
            LOG_WARN("RTC time is not reliable, set default time %04u-%02u-%02u %02u:%02u:%02u",
                     (unsigned int)default_time.year,
                     (unsigned int)default_time.month,
                     (unsigned int)default_time.day,
                     (unsigned int)default_time.hour,
                     (unsigned int)default_time.minute,
                     (unsigned int)default_time.second);

            if (sd3078_set_time(&soft_i2c_bus1, &default_time) != SD3078_OK)
            {
                LOG_ERROR("SD3078 set default time failed");
            }
            else
            {
                (void)sd3078_clear_status_flags(&soft_i2c_bus1);
            }
        }
    }

    while (1)
    {
        if (sd3078_get_time(&soft_i2c_bus1, &now) == SD3078_OK)
        {
            (void)sd3078_get_status(&soft_i2c_bus1, &status);
            (void)sd3078_read_temperature_celsius_x10(&soft_i2c_bus1, &temperature_x10);
            (void)sd3078_read_battery_mv(&soft_i2c_bus1, &battery_mv);
            sd3078_split_temperature_x10(temperature_x10, &temperature_sign, &temperature_integer, &temperature_decimal);

            LOG_INFO("RTC %04u-%02u-%02u W%u %02u:%02u:%02u status:0x%02X temp:%s%u.%uC vbat:%umV",
                     (unsigned int)now.year,
                     (unsigned int)now.month,
                     (unsigned int)now.day,
                     (unsigned int)now.weekday,
                     (unsigned int)now.hour,
                     (unsigned int)now.minute,
                     (unsigned int)now.second,
                     (unsigned int)status,
                     temperature_sign,
                     (unsigned int)temperature_integer,
                     (unsigned int)temperature_decimal,
                     (unsigned int)battery_mv);
        }
        else
        {
            LOG_ERROR("SD3078 read time failed");
        }

        HAL_GPIO_TogglePin(CORE_LED_GPIO_Port, CORE_LED_Pin);
        HAL_Delay(1000U);
    }
}
void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_ON;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLM = 4;
    RCC_OscInitStruct.PLL.PLLN = 168;
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
    RCC_OscInitStruct.PLL.PLLQ = 4;
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) { Error_Handler(); }
    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;
    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK) { Error_Handler(); }
}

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
    if (HAL_UART_Init(&huart1) != HAL_OK) { Error_Handler(); }
}

static void MX_USART3_UART_Init(void)
{
    huart3.Instance = USART3;
    huart3.Init.BaudRate = 115200;
    huart3.Init.WordLength = UART_WORDLENGTH_8B;
    huart3.Init.StopBits = UART_STOPBITS_1;
    huart3.Init.Parity = UART_PARITY_NONE;
    huart3.Init.Mode = UART_MODE_TX_RX;
    huart3.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart3.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&huart3) != HAL_OK) { Error_Handler(); }
}

static void MX_ADC1_Init(void)
{
    ADC_ChannelConfTypeDef sConfig = {0};
    hadc1.Instance = ADC1;
    hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
    hadc1.Init.Resolution = ADC_RESOLUTION_12B;
    hadc1.Init.ScanConvMode = DISABLE;
    hadc1.Init.ContinuousConvMode = DISABLE;
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
    hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    hadc1.Init.NbrOfConversion = 1;
    hadc1.Init.DMAContinuousRequests = DISABLE;
    hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
    if (HAL_ADC_Init(&hadc1) != HAL_OK) { Error_Handler(); }
    sConfig.Channel = ADC_CHANNEL_10;
    sConfig.Rank = 1;
    sConfig.SamplingTime = ADC_SAMPLETIME_144CYCLES;
    if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK) { Error_Handler(); }
}

static void MX_TIM13_Init(void)
{
    TIM_OC_InitTypeDef sConfigOC = {0};
    htim13.Instance = TIM13;
    htim13.Init.Prescaler = 83;
    htim13.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim13.Init.Period = 999;
    htim13.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim13.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if (HAL_TIM_PWM_Init(&htim13) != HAL_OK) { Error_Handler(); }
    sConfigOC.OCMode = TIM_OCMODE_PWM1;
    sConfigOC.Pulse = 500;
    sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
    sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
    if (HAL_TIM_PWM_ConfigChannel(&htim13, &sConfigOC, TIM_CHANNEL_1) != HAL_OK) { Error_Handler(); }
    HAL_TIM_MspPostInit(&htim13);
}

static void MX_TIM9_Init(void)
{
    TIM_OC_InitTypeDef sConfigOC = {0};
    htim9.Instance = TIM9;
    htim9.Init.Prescaler = 83;
    htim9.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim9.Init.Period = 999;
    htim9.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim9.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if (HAL_TIM_PWM_Init(&htim9) != HAL_OK) { Error_Handler(); }
    sConfigOC.OCMode = TIM_OCMODE_PWM1;
    sConfigOC.Pulse = 0;
    sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
    sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
    if (HAL_TIM_PWM_ConfigChannel(&htim9, &sConfigOC, TIM_CHANNEL_1) != HAL_OK) { Error_Handler(); }
    if (HAL_TIM_PWM_ConfigChannel(&htim9, &sConfigOC, TIM_CHANNEL_2) != HAL_OK) { Error_Handler(); }
    HAL_TIM_MspPostInit(&htim9);
}

static void MX_TIM3_Init(void)
{
    TIM_Encoder_InitTypeDef sConfig = {0};
    TIM_MasterConfigTypeDef sMasterConfig = {0};
    htim3.Instance = TIM3;
    htim3.Init.Prescaler = 0;
    htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim3.Init.Period = 65535;
    htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    sConfig.EncoderMode = TIM_ENCODERMODE_TI12;
    sConfig.IC1Polarity = TIM_ICPOLARITY_RISING;
    sConfig.IC1Selection = TIM_ICSELECTION_DIRECTTI;
    sConfig.IC1Prescaler = TIM_ICPSC_DIV1;
    sConfig.IC1Filter = 10;
    sConfig.IC2Polarity = TIM_ICPOLARITY_RISING;
    sConfig.IC2Selection = TIM_ICSELECTION_DIRECTTI;
    sConfig.IC2Prescaler = TIM_ICPSC_DIV1;
    sConfig.IC2Filter = 10;
    if (HAL_TIM_Encoder_Init(&htim3, &sConfig) != HAL_OK) { Error_Handler(); }
    sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
    sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
    if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig) != HAL_OK) { Error_Handler(); }
}

static void MX_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();
    HAL_GPIO_WritePin(CORE_LED_GPIO_Port, CORE_LED_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(HX711_SCK_GPIO_Port, HX711_SCK_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(RS485_DE_GPIO_Port, RS485_DE_Pin, GPIO_PIN_RESET);
    GPIO_InitStruct.Pin = CORE_LED_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(CORE_LED_GPIO_Port, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = HX711_DOUT_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(HX711_DOUT_GPIO_Port, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = HX711_SCK_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(HX711_SCK_GPIO_Port, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = BUZZER_Pin;
    HAL_GPIO_Init(BUZZER_GPIO_Port, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = WS2812_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    HAL_GPIO_Init(WS2812_GPIO_Port, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = ONEWIRE_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(ONEWIRE_GPIO_Port, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = RS485_DE_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(RS485_DE_GPIO_Port, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = KEY1_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLDOWN;
    HAL_GPIO_Init(KEY1_GPIO_Port, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = KEY2_Pin;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(KEY2_GPIO_Port, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = KEY3_Pin;
    GPIO_InitStruct.Pull = GPIO_PULLDOWN;
    HAL_GPIO_Init(KEY3_GPIO_Port, &GPIO_InitStruct);
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}
