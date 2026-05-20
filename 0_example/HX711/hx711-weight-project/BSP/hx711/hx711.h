/*
 * Copyright (c) 2006-2026, LCKFB Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-19     LCKFB-YZH    add HX711 scale BSP
 */
#ifndef __HX711_H
#define __HX711_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>

#define HX711_READY_TIMEOUT_MS 100U
#define HX711_BOOT_ZERO_SAMPLES 16U
#define HX711_COUNTS_PER_GRAM 430L

typedef struct
{
    int32_t zero_offset;
    int32_t tare_offset;
    int32_t filtered_raw;
    int32_t stable_reference;
    uint8_t filter_ready;
    uint8_t stable_count;
    uint8_t stable;
    uint8_t tare_enabled;
    uint8_t display_net;
} hx711_scale_t;

typedef struct
{
    const char *mode;
    char sign;
    int32_t weight_g;
    int32_t weight_mg;
    int32_t gross_mg;
    int32_t tare_mg;
    int32_t raw;
    uint8_t stable;
} hx711_scale_display_t;

void hx711_scale_init(hx711_scale_t *scale);
uint8_t hx711_read_raw(int32_t *raw);
uint8_t hx711_read_average(uint8_t samples, int32_t *average);
uint8_t hx711_scale_boot_zero(hx711_scale_t *scale, uint8_t samples);
uint8_t hx711_scale_update(hx711_scale_t *scale);
void hx711_scale_zero(hx711_scale_t *scale);
void hx711_scale_tare(hx711_scale_t *scale);
void hx711_scale_tare_clear(hx711_scale_t *scale);
void hx711_scale_display_toggle(hx711_scale_t *scale);
void hx711_scale_set_display_net(hx711_scale_t *scale, uint8_t enable);
uint8_t hx711_scale_is_stable(const hx711_scale_t *scale);
uint8_t hx711_scale_is_display_net(const hx711_scale_t *scale);
uint8_t hx711_scale_is_tare_enabled(const hx711_scale_t *scale);
int32_t hx711_scale_get_zero_offset(const hx711_scale_t *scale);
int32_t hx711_scale_get_tare_offset(const hx711_scale_t *scale);
void hx711_scale_get_display(const hx711_scale_t *scale, hx711_scale_display_t *display);
int32_t hx711_counts_to_mg(int32_t counts);

#ifdef __cplusplus
}
#endif

#endif
