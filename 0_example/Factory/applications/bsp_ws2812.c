/*
 * Copyright (c) 2025 LCKFB-YZH
 * Description: WS2812 Driver
 */
#include "bsp_ws2812.h"
#include "rtthread.h"
#include <stdlib.h>
#include <math.h>

// ================= 私有变量 =================
#define WS2812_LEADING_RESET_LEN   WS2812_RESET_LEN   // 根据定时器 1bit 周期计算，确保 >= 50us，值为300时RESET时间约为628us
#define WS2812_TRAILING_RESET_LEN  WS2812_RESET_LEN   //
// 缓冲区结构: [RESET_HEAD][LED1 (24)][LED2 (24)]...[LEDn (24)][RESET_TAIL]
static volatile uint32_t ws2812_buffer[WS2812_LEADING_RESET_LEN +
                                       WS2812_MAX_LEDS * 24 +
                                       WS2812_TRAILING_RESET_LEN];
static uint16_t num_leds = WS2812_MAX_LEDS;

static uint32_t effect_speed = 100;
static uint32_t last_update = 0;
static EffectType current_effect = EFFECT_STATIC;
static uint32_t effect_position = 0;
static uint8_t effect_direction = 1;

// 同步信号量
static rt_sem_t ws_sem = RT_NULL;

// ================= 核心驱动实现 =================

void ws2812_init(void) {
    if (ws_sem == RT_NULL) {
        ws_sem = rt_sem_create("ws_lock", 1, RT_IPC_FLAG_FIFO);
    }

    // 初始全黑
    ws2812_set_all(0, 0, 0);

    // 填充前置与尾部 reset 槽位为 0（低电平）
    for (uint16_t i = 0; i < WS2812_LEADING_RESET_LEN; i++) {
        ws2812_buffer[i] = 0;
    }
    for (uint16_t i = WS2812_LEADING_RESET_LEN + num_leds * 24;
         i < sizeof(ws2812_buffer) / sizeof(ws2812_buffer[0]); i++) {
        ws2812_buffer[i] = 0;
         }

    ws2812_update();
}

void ws2812_wait_for_ready(void) {
    if (ws_sem != RT_NULL) {
        rt_sem_take(ws_sem, RT_WAITING_FOREVER);
    }
}

void ws2812_set_xy(uint8_t x, uint8_t y, uint8_t r, uint8_t g, uint8_t b) {
    uint16_t index = (y * 8) + x;
    ws2812_set_pixel(index, r, g, b);
}

// 作者: LCKFB-YZH
void ws2812_set_pixel(uint16_t index, uint8_t r, uint8_t g, uint8_t b) {
    if (index >= num_leds) return;

    // 数据区起点需要跳过前置 reset
    uint32_t* buffer_ptr = (uint32_t*)&ws2812_buffer[WS2812_LEADING_RESET_LEN + index * 24];

    uint32_t color = ((uint32_t)g << 16) | ((uint32_t)r << 8) | b; // GRB
    for (int8_t i = 23; i >= 0; i--) {
        *buffer_ptr++ = (color & (1UL << i)) ? WS2812_T1H : WS2812_T0H;
    }
}

void ws2812_set_all(uint8_t r, uint8_t g, uint8_t b) {
    for (uint16_t i = 0; i < num_leds; i++) {
        ws2812_set_pixel(i, r, g, b);
    }
}

// 作者: LCKFB-YZH
void ws2812_update(void) {
    // 发送包含前置 reset、数据区、尾部 reset 的整个缓冲区
    HAL_TIM_PWM_Start_DMA(WS2812_TIM_HANDLE, WS2812_TIM_CHANNEL,
                          (uint32_t*)ws2812_buffer,
                          sizeof(ws2812_buffer) / sizeof(ws2812_buffer[0]) - 1);
}

// HAL 库 PWM Pulse 完成回调
void HAL_TIM_PWM_PulseFinishedCallback(TIM_HandleTypeDef *htim)
{
    if (htim == WS2812_TIM_HANDLE && htim->Channel == HAL_TIM_ACTIVE_CHANNEL_4)
    {
        HAL_TIM_PWM_Stop_DMA(WS2812_TIM_HANDLE, WS2812_TIM_CHANNEL);
        if (ws_sem != RT_NULL) {
            rt_sem_release(ws_sem);
        }
    }
}


// ================= 效果逻辑 =================

void ws2812_set_effect(EffectType effect) {
    current_effect = effect;
    effect_position = 0;
    effect_direction = 1;
}

void ws2812_set_speed(uint32_t speed_ms) {
    effect_speed = speed_ms;
}

// 优化版 HSV 转 RGB 函数，包含边界检查和性能优化
void hsv_to_rgb(float h, float s, float v, uint8_t *r, uint8_t *g, uint8_t *b)
{
    // 规范化输入值
    if (s <= 0.0f) {
        // 无色彩 - 灰度值
        uint8_t val = (uint8_t)(v * 255);
        *r = *g = *b = val;
        return;
    }

    if (v <= 0.0f) {
        // 全黑
        *r = *g = *b = 0;
        return;
    }

    // 规范化色相角度
    h = fmodf(h, 360.0f);
    if (h < 0) h += 360.0f;

    // 计算色相区域 (0-5)
    int region = (int)(h / 60.0f);
    // 区域内的余数 (0.0 - 1.0)
    float fraction = (h - (region * 60.0f)) / 60.0f;

    // 计算RGB分量
    float p = v * (1.0f - s);
    float q = v * (1.0f - s * fraction);
    float t = v * (1.0f - s * (1.0f - fraction));

    // 根据色相区域分配分量
    switch (region) {
    case 0: *r = v * 255; *g = t * 255; *b = p * 255; break;
    case 1: *r = q * 255; *g = v * 255; *b = p * 255; break;
    case 2: *r = p * 255; *g = v * 255; *b = t * 255; break;
    case 3: *r = p * 255; *g = q * 255; *b = v * 255; break;
    case 4: *r = t * 255; *g = p * 255; *b = v * 255; break;
    default: *r = v * 255; *g = p * 255; *b = q * 255; break;
    }
}

void ws2812_run_effect(uint32_t current_time) {
    if (current_time - last_update < effect_speed) return;

    // 关键同步点：等待上一帧发送完毕
    ws2812_wait_for_ready();

    last_update = current_time;

    static uint8_t breath_val = 0;
    static uint8_t breath_dir = 1;
    static uint32_t wipe_color = 0;

    switch (current_effect) {
        case EFFECT_STATIC: break;

        case EFFECT_BLINK:
            if (effect_position % 2 == 0) ws2812_set_all(255, 255, 255);
            else ws2812_set_all(0, 0, 0);
            effect_position++;
            break;

        case EFFECT_BREATH: {
            static uint8_t breath_color_index = 0;
            if (breath_dir) {
                breath_val += 5;
                if (breath_val >= 250) breath_dir = 0;
            } else {
                breath_val -= 5;
                if (breath_val <= 5) {
                    breath_dir = 1;
                    breath_color_index = (breath_color_index + 1) % 3;
                }
            }
            switch (breath_color_index) {
                case 0: ws2812_set_pixel(0, breath_val, 0, 0); break;
                case 1: ws2812_set_pixel(1, 0, breath_val, 0); break;
                case 2: ws2812_set_pixel(2, 0, 0, breath_val); break;
            }
            break;
        }

        case EFFECT_COLOR_WIPE:
            if (effect_position >= num_leds) {
                effect_position = 0;
                uint8_t r = rand() % 80;
                uint8_t g = rand() % 80;
                uint8_t b = rand() % 80;
                wipe_color = (r << 16) | (g << 8) | b;
            }
            ws2812_set_pixel(effect_position,
                            (wipe_color >> 16) & 0xFF,
                            (wipe_color >> 8) & 0xFF,
                            wipe_color & 0xFF);
            effect_position++;
            break;

    case EFFECT_RAINBOW: {
        static uint16_t offset = 0;
        const uint16_t step = 1; // 步进值，控制速度
        const float max_brightness = 0.9f; // 100/255≈0.392

        // 使用32位值避免溢出
        offset = (offset + step) % (360 * 2);

        for(uint16_t i = 0; i < num_leds; i++) {
            // 使用浮点确保平滑过渡（如有FPU）
            float hue = fmod((i * 360.0f / num_leds) + offset, 360.0f);

            // 使用HSV转换，限制亮度在100以下
            uint8_t r, g, b;
            hsv_to_rgb(hue, 1.0f, max_brightness, &r, &g, &b);

            ws2812_set_pixel(i, r, g, b);
        }
        break;
    }
        default: break;
    }

    if (current_effect != EFFECT_STATIC) {
        ws2812_update();
    } else {
        if (ws_sem != RT_NULL) rt_sem_release(ws_sem);
    }
}