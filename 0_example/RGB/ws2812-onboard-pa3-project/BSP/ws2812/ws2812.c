/*
 * Copyright (c) 2006-2026, LCKFB Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-19     LCKFB-YZH    add WS2812 PWM DMA BSP
 */
#include "ws2812.h"

#define WS2812_BUFFER_LEN (WS2812_RESET_LEN + WS2812_LED_NUM * 24U + WS2812_RESET_LEN)

static uint32_t ws2812_buffer[WS2812_BUFFER_LEN];
static volatile uint8_t ws2812_busy;

void ws2812_wait_ready(void)
{
    while (ws2812_busy != 0U)
    {
    }
}

void ws2812_init(void)
{
    uint16_t i;

    ws2812_busy = 0U;
    for (i = 0U; i < WS2812_BUFFER_LEN; i++)
    {
        ws2812_buffer[i] = 0U;
    }

    ws2812_set_all(0U, 0U, 0U);
    ws2812_update();
    ws2812_wait_ready();
}

void ws2812_set_pixel(uint16_t index, uint8_t red, uint8_t green, uint8_t blue)
{
    uint32_t color;
    uint32_t *buffer;
    int8_t bit;

    if (index >= WS2812_LED_NUM)
    {
        return;
    }

    color = ((uint32_t)green << 16) | ((uint32_t)red << 8) | blue;
    buffer = &ws2812_buffer[WS2812_RESET_LEN + index * 24U];

    for (bit = 23; bit >= 0; bit--)
    {
        *buffer = ((color & (1UL << bit)) != 0U) ? WS2812_T1H : WS2812_T0H;
        buffer++;
    }
}

void ws2812_set_all(uint8_t red, uint8_t green, uint8_t blue)
{
    uint16_t index;

    for (index = 0U; index < WS2812_LED_NUM; index++)
    {
        ws2812_set_pixel(index, red, green, blue);
    }
}

void ws2812_update(void)
{
    ws2812_wait_ready();
    ws2812_busy = 1U;

    if (HAL_TIM_PWM_Start_DMA(WS2812_TIM_HANDLE, WS2812_TIM_CHANNEL, ws2812_buffer, WS2812_BUFFER_LEN) != HAL_OK)
    {
        ws2812_busy = 0U;
    }
}

void HAL_TIM_PWM_PulseFinishedCallback(TIM_HandleTypeDef *htim)
{
    if ((htim == WS2812_TIM_HANDLE) && (htim->Channel == WS2812_TIM_ACTIVE_CHANNEL))
    {
        HAL_TIM_PWM_Stop_DMA(WS2812_TIM_HANDLE, WS2812_TIM_CHANNEL);
        ws2812_busy = 0U;
    }
}
