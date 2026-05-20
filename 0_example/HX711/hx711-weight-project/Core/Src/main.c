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
#include "hx711.h"
#include <stdint.h>

#if defined(__GNUC__) && !defined(__ARMCC_VERSION)
#define RETARGET_ENABLE 1
#include "retarget.h"
#else
#define RETARGET_ENABLE 0
#endif

#define LOG_TAG "MAIN"
#include "lckfb_log_port.h"

#define HX711_PRINT_PERIOD_MS 250U
#define KEY_LONG_PRESS_MS 1200U

#define KEY_EVENT_KEY1 0x01U
#define KEY_EVENT_KEY2 0x02U
#define KEY_EVENT_KEY3 0x04U

UART_HandleTypeDef huart1;
UART_HandleTypeDef huart3;
ADC_HandleTypeDef hadc1;
TIM_HandleTypeDef htim3;
TIM_HandleTypeDef htim9;
TIM_HandleTypeDef htim13;

typedef struct
{
    uint8_t pressed;
    uint32_t press_tick;
} key_state_t;

static volatile uint8_t g_key_event;
static hx711_scale_t g_scale;
static key_state_t g_key1_state;
static key_state_t g_key2_state;
static key_state_t g_key3_state;

void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_USART3_UART_Init(void);
static void MX_ADC1_Init(void);
static void MX_TIM13_Init(void);
static void MX_TIM9_Init(void);
static void MX_TIM3_Init(void);
void HAL_TIM_MspPostInit(TIM_HandleTypeDef *htim);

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

static void buzzer_beep(uint16_t time_ms)
{
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_SET);
    HAL_Delay(time_ms);
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_RESET);
}

static uint8_t key_pressed(GPIO_TypeDef *port, uint16_t pin, uint8_t active_high)
{
    GPIO_PinState state = HAL_GPIO_ReadPin(port, pin);

    return (active_high != 0U) ? (state == GPIO_PIN_SET) : (state == GPIO_PIN_RESET);
}

static void key_handle_event(key_state_t *key, uint8_t pressed, uint32_t now, void (*short_cb)(void), void (*long_cb)(void))
{
    if ((pressed != 0U) && (key->pressed == 0U))
    {
        key->pressed = 1U;
        key->press_tick = now;
    }
    else if ((pressed == 0U) && (key->pressed != 0U))
    {
        key->pressed = 0U;
        if ((now - key->press_tick) >= KEY_LONG_PRESS_MS)
        {
            long_cb();
        }
        else
        {
            short_cb();
        }
    }
}

static void key1_short_action(void)
{
    if (hx711_scale_is_stable(&g_scale) == 0U)
    {
        LOG_INFO("Tare ignored, scale is not stable");
        return;
    }
    hx711_scale_tare(&g_scale);
    LOG_INFO("Tare done, tare:%ld", (long)hx711_scale_get_tare_offset(&g_scale));
    buzzer_beep(40U);
}

static void key1_long_action(void)
{
    hx711_scale_tare_clear(&g_scale);
    LOG_INFO("Tare cleared");
    buzzer_beep(120U);
}

static void key2_short_action(void)
{
    if (hx711_scale_is_stable(&g_scale) == 0U)
    {
        LOG_INFO("Zero ignored, scale is not stable");
        return;
    }
    hx711_scale_zero(&g_scale);
    LOG_INFO("Zero done, offset:%ld", (long)hx711_scale_get_zero_offset(&g_scale));
    buzzer_beep(40U);
}

static void key2_long_action(void)
{
    key2_short_action();
}

static void key3_short_action(void)
{
    hx711_scale_display_toggle(&g_scale);
    LOG_INFO("Display mode:%s", (hx711_scale_is_display_net(&g_scale) != 0U) ? "NET" : "GROSS");
    buzzer_beep(40U);
}

static void key3_long_action(void)
{
    hx711_scale_set_display_net(&g_scale, 1U);
    hx711_scale_tare_clear(&g_scale);
    LOG_INFO("Tare cleared");
    buzzer_beep(120U);
}

static void key_poll_events(void)
{
    uint8_t events;
    uint32_t now;

    __disable_irq();
    events = g_key_event;
    g_key_event = 0U;
    __enable_irq();

    if (events == 0U)
    {
        return;
    }

    HAL_Delay(20U);
    now = HAL_GetTick();

    if ((events & KEY_EVENT_KEY1) != 0U)
    {
        key_handle_event(&g_key1_state, key_pressed(KEY1_GPIO_Port, KEY1_Pin, 1U), now, key1_short_action, key1_long_action);
    }
    if ((events & KEY_EVENT_KEY2) != 0U)
    {
        key_handle_event(&g_key2_state, key_pressed(KEY2_GPIO_Port, KEY2_Pin, 0U), now, key2_short_action, key2_long_action);
    }
    if ((events & KEY_EVENT_KEY3) != 0U)
    {
        key_handle_event(&g_key3_state, key_pressed(KEY3_GPIO_Port, KEY3_Pin, 1U), now, key3_short_action, key3_long_action);
    }
}

static void scale_print(const hx711_scale_t *scale)
{
    hx711_scale_display_t display;

    hx711_scale_get_display(scale, &display);

    LOG_INFO("%s %c%ld.%03ldg gross:%ldmg tare:%ldmg raw:%ld %s",
             display.mode,
             display.sign,
             (long)display.weight_g,
             (long)display.weight_mg,
             (long)display.gross_mg,
             (long)display.tare_mg,
             (long)display.raw,
             (display.stable != 0U) ? "STABLE" : "MOVING");
}

int main(void)
{
    uint32_t last_print_tick = 0U;

    board_common_init();
    hx711_scale_init(&g_scale);
    LOG_INFO("HX711 demo: PB0=DOUT PB1=SCK, set SW7 BIT2 to HX711 side");
    LOG_INFO("KEY1 short=tare, KEY1 long=clear tare, KEY2=zero, KEY3=net/gross");

    if (hx711_scale_boot_zero(&g_scale, HX711_BOOT_ZERO_SAMPLES) == 0U)
    {
        LOG_ERROR("HX711 not ready, check wiring and SW7 BIT2");
        Error_Handler();
    }
    LOG_INFO("Boot zero done, offset:%ld", (long)hx711_scale_get_zero_offset(&g_scale));

    while (1)
    {
        key_poll_events();

        (void)hx711_scale_update(&g_scale);

        if ((HAL_GetTick() - last_print_tick) >= HX711_PRINT_PERIOD_MS)
        {
            last_print_tick = HAL_GetTick();
            scale_print(&g_scale);
            HAL_GPIO_TogglePin(CORE_LED_GPIO_Port, CORE_LED_Pin);
        }
    }
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == KEY1_Pin)
    {
        g_key_event |= KEY_EVENT_KEY1;
    }
    else if (GPIO_Pin == KEY2_Pin)
    {
        g_key_event |= KEY_EVENT_KEY2;
    }
    else if (GPIO_Pin == KEY3_Pin)
    {
        g_key_event |= KEY_EVENT_KEY3;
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
    GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING_FALLING;
    GPIO_InitStruct.Pull = GPIO_PULLDOWN;
    HAL_GPIO_Init(KEY1_GPIO_Port, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = KEY2_Pin;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(KEY2_GPIO_Port, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = KEY3_Pin;
    GPIO_InitStruct.Pull = GPIO_PULLDOWN;
    HAL_GPIO_Init(KEY3_GPIO_Port, &GPIO_InitStruct);
    HAL_NVIC_SetPriority(EXTI0_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(EXTI0_IRQn);
    HAL_NVIC_SetPriority(EXTI9_5_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);
    HAL_NVIC_SetPriority(EXTI15_10_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}
