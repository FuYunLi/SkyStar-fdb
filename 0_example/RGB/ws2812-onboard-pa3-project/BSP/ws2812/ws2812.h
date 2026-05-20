/*
 * Copyright (c) 2006-2026, LCKFB Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-19     LCKFB-YZH    add WS2812 PWM DMA BSP
 */
#ifndef __WS2812_H
#define __WS2812_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>

extern TIM_HandleTypeDef htim5;

#define WS2812_LED_NUM      3U
#define WS2812_TIM_HANDLE   (&htim5)
#define WS2812_TIM_CHANNEL  TIM_CHANNEL_4
#define WS2812_TIM_ACTIVE_CHANNEL HAL_TIM_ACTIVE_CHANNEL_4

#define WS2812_T0H          25U
#define WS2812_T1H          50U
#define WS2812_RESET_LEN    500U

void ws2812_init(void);
void ws2812_set_pixel(uint16_t index, uint8_t red, uint8_t green, uint8_t blue);
void ws2812_set_all(uint8_t red, uint8_t green, uint8_t blue);
void ws2812_update(void);
void ws2812_wait_ready(void);

#ifdef __cplusplus
}
#endif

#endif
