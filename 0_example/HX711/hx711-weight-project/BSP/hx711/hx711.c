/*
 * Copyright (c) 2006-2026, LCKFB Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-19     LCKFB-YZH    add HX711 scale BSP
 */
#include "hx711.h"

#define HX711_FILTER_SHIFT 3U
#define HX711_STABLE_WINDOW_COUNTS 80L
#define HX711_STABLE_SAMPLE_COUNT 8U
#define HX711_DISPLAY_DEADBAND_COUNTS 30L
#define HX711_ZERO_TRACKING_COUNTS 20L

static void hx711_delay_cycles(volatile uint32_t cycles)
{
    while (cycles-- != 0U)
    {
        __NOP();
    }
}

static int32_t hx711_abs_i32(int32_t value)
{
    return (value < 0) ? -value : value;
}

static uint8_t hx711_wait_ready(uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();

    while (HAL_GPIO_ReadPin(HX711_DOUT_GPIO_Port, HX711_DOUT_Pin) == GPIO_PIN_SET)
    {
        if ((HAL_GetTick() - start) >= timeout_ms)
        {
            return 0U;
        }
    }

    return 1U;
}

static int32_t hx711_scale_get_gross_counts(const hx711_scale_t *scale)
{
    return scale->filtered_raw - scale->zero_offset;
}

static int32_t hx711_scale_get_net_counts(const hx711_scale_t *scale)
{
    return hx711_scale_get_gross_counts(scale) - scale->tare_offset;
}

static void hx711_scale_filter_update(hx711_scale_t *scale, int32_t raw)
{
    int32_t diff;

    if (scale->filter_ready == 0U)
    {
        scale->filtered_raw = raw;
        scale->stable_reference = raw;
        scale->filter_ready = 1U;
        return;
    }

    scale->filtered_raw += (raw - scale->filtered_raw) >> HX711_FILTER_SHIFT;
    diff = hx711_abs_i32(scale->filtered_raw - scale->stable_reference);

    if (diff <= HX711_STABLE_WINDOW_COUNTS)
    {
        if (scale->stable_count < HX711_STABLE_SAMPLE_COUNT)
        {
            scale->stable_count++;
        }
    }
    else
    {
        scale->stable_reference = scale->filtered_raw;
        scale->stable_count = 0U;
    }

    scale->stable = (scale->stable_count >= HX711_STABLE_SAMPLE_COUNT) ? 1U : 0U;
}

static void hx711_scale_zero_tracking(hx711_scale_t *scale)
{
    int32_t gross_counts = hx711_scale_get_gross_counts(scale);

    if ((scale->stable != 0U) && (scale->tare_enabled == 0U) && (hx711_abs_i32(gross_counts) <= HX711_ZERO_TRACKING_COUNTS))
    {
        scale->zero_offset = scale->filtered_raw;
    }
}

void hx711_scale_init(hx711_scale_t *scale)
{
    scale->zero_offset = 0;
    scale->tare_offset = 0;
    scale->filtered_raw = 0;
    scale->stable_reference = 0;
    scale->filter_ready = 0U;
    scale->stable_count = 0U;
    scale->stable = 0U;
    scale->tare_enabled = 0U;
    scale->display_net = 1U;
}

int32_t hx711_counts_to_mg(int32_t counts)
{
    if (HX711_COUNTS_PER_GRAM == 0L)
    {
        return counts;
    }

    return (int32_t)(((int64_t)counts * 1000LL) / HX711_COUNTS_PER_GRAM);
}

uint8_t hx711_read_raw(int32_t *raw)
{
    uint32_t data = 0U;
    uint8_t i;

    if (hx711_wait_ready(HX711_READY_TIMEOUT_MS) == 0U)
    {
        return 0U;
    }

    for (i = 0U; i < 24U; i++)
    {
        HAL_GPIO_WritePin(HX711_SCK_GPIO_Port, HX711_SCK_Pin, GPIO_PIN_SET);
        hx711_delay_cycles(30U);
        data = (data << 1) | ((HAL_GPIO_ReadPin(HX711_DOUT_GPIO_Port, HX711_DOUT_Pin) == GPIO_PIN_SET) ? 1U : 0U);
        HAL_GPIO_WritePin(HX711_SCK_GPIO_Port, HX711_SCK_Pin, GPIO_PIN_RESET);
        hx711_delay_cycles(30U);
    }

    HAL_GPIO_WritePin(HX711_SCK_GPIO_Port, HX711_SCK_Pin, GPIO_PIN_SET);
    hx711_delay_cycles(30U);
    HAL_GPIO_WritePin(HX711_SCK_GPIO_Port, HX711_SCK_Pin, GPIO_PIN_RESET);

    if ((data & 0x800000U) != 0U)
    {
        data |= 0xFF000000U;
    }

    *raw = (int32_t)data;
    return 1U;
}

uint8_t hx711_read_average(uint8_t samples, int32_t *average)
{
    int64_t sum = 0;
    uint8_t count = 0U;
    int32_t raw = 0;

    while (count < samples)
    {
        if (hx711_read_raw(&raw) == 0U)
        {
            return 0U;
        }

        sum += raw;
        count++;
        HAL_Delay(5U);
    }

    *average = (int32_t)(sum / samples);
    return 1U;
}

uint8_t hx711_scale_boot_zero(hx711_scale_t *scale, uint8_t samples)
{
    if (hx711_read_average(samples, &scale->zero_offset) == 0U)
    {
        return 0U;
    }

    scale->filtered_raw = scale->zero_offset;
    scale->stable_reference = scale->zero_offset;
    scale->filter_ready = 1U;
    scale->stable_count = 0U;
    scale->stable = 0U;
    scale->tare_offset = 0;
    scale->tare_enabled = 0U;
    scale->display_net = 1U;

    return 1U;
}

uint8_t hx711_scale_update(hx711_scale_t *scale)
{
    int32_t raw = 0;

    if (hx711_read_raw(&raw) == 0U)
    {
        return 0U;
    }

    hx711_scale_filter_update(scale, raw);
    hx711_scale_zero_tracking(scale);

    return 1U;
}

void hx711_scale_zero(hx711_scale_t *scale)
{
    scale->zero_offset = scale->filtered_raw;
    scale->tare_offset = 0;
    scale->tare_enabled = 0U;
}

void hx711_scale_tare(hx711_scale_t *scale)
{
    scale->tare_offset = hx711_scale_get_gross_counts(scale);
    scale->tare_enabled = 1U;
    scale->display_net = 1U;
}

void hx711_scale_tare_clear(hx711_scale_t *scale)
{
    scale->tare_offset = 0;
    scale->tare_enabled = 0U;
}

void hx711_scale_display_toggle(hx711_scale_t *scale)
{
    scale->display_net = (scale->display_net == 0U) ? 1U : 0U;
}

void hx711_scale_set_display_net(hx711_scale_t *scale, uint8_t enable)
{
    scale->display_net = (enable != 0U) ? 1U : 0U;
}

uint8_t hx711_scale_is_stable(const hx711_scale_t *scale)
{
    return scale->stable;
}

uint8_t hx711_scale_is_display_net(const hx711_scale_t *scale)
{
    return scale->display_net;
}

uint8_t hx711_scale_is_tare_enabled(const hx711_scale_t *scale)
{
    return scale->tare_enabled;
}

int32_t hx711_scale_get_zero_offset(const hx711_scale_t *scale)
{
    return scale->zero_offset;
}

int32_t hx711_scale_get_tare_offset(const hx711_scale_t *scale)
{
    return scale->tare_offset;
}

void hx711_scale_get_display(const hx711_scale_t *scale, hx711_scale_display_t *display)
{
    int32_t gross_counts = hx711_scale_get_gross_counts(scale);
    int32_t net_counts = hx711_scale_get_net_counts(scale);
    int32_t display_counts = (scale->display_net != 0U) ? net_counts : gross_counts;
    int32_t display_mg;

    if (hx711_abs_i32(display_counts) <= HX711_DISPLAY_DEADBAND_COUNTS)
    {
        display_counts = 0;
    }

    display_mg = hx711_counts_to_mg(display_counts);
    display->mode = (scale->display_net != 0U) ? "NET" : "GROSS";
    display->sign = '+';

    if (display_mg < 0)
    {
        display->sign = '-';
        display_mg = -display_mg;
    }

    display->weight_g = display_mg / 1000;
    display->weight_mg = display_mg % 1000;
    display->gross_mg = hx711_counts_to_mg(gross_counts);
    display->tare_mg = hx711_counts_to_mg(scale->tare_offset);
    display->raw = scale->filtered_raw;
    display->stable = scale->stable;
}
