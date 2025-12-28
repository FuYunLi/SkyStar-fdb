/*
* Copyright (c) 2025 LCKFB-YZH
 * Description: WS2812 Driver Header (Clean Version)
 */
#ifndef BSP_WS2812_H
#define BSP_WS2812_H

#include "main.h"
#include "stm32f4xx_hal.h"

extern TIM_HandleTypeDef htim5;

// ================= 用户配置区 =================
#define WS2812_MAX_LEDS    3        // 最大LED数量
#define WS2812_TIM_HANDLE  &htim5   // 定时器句柄指针
#define WS2812_TIM_CHANNEL TIM_CHANNEL_4

#define WS2812_T0H       25   // 0码
#define WS2812_T1H       50   // 1码
#define WS2812_RESET_LEN 500   // 复位信号 (低电平个数)

// 灯光效果枚举
typedef enum {
    EFFECT_STATIC = 0,
    EFFECT_BLINK,
    EFFECT_BREATH,
    EFFECT_COLOR_WIPE,
    EFFECT_COLOR_WIPE_INVERSE,
    EFFECT_COLOR_WIPE_REVERSE,
    EFFECT_RAINBOW,
    EFFECT_COUNT
} EffectType;

// ================= 函数声明 =================
void ws2812_init(void);
void ws2812_set_pixel(uint16_t index, uint8_t r, uint8_t g, uint8_t b);
void ws2812_set_xy(uint8_t x, uint8_t y, uint8_t r, uint8_t g, uint8_t b);
void ws2812_set_all(uint8_t r, uint8_t g, uint8_t b);
void ws2812_update(void);
void ws2812_wait_for_ready(void);

void ws2812_set_effect(EffectType effect);
void ws2812_set_speed(uint32_t speed_ms);
void ws2812_run_effect(uint32_t current_time);

#endif // BSP_WS2812_H