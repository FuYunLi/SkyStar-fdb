/*
 * Copyright (c) 2006-2026, LCKFB Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-19     LCKFB-YZH    add SD3078 RTC BSP driver
 */
#ifndef __SD3078_H__
#define __SD3078_H__

#include <stdbool.h>
#include <stdint.h>
#include "soft_i2c.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SD3078_ADDR                         0x32U
#define SD3078_CHARGE_2K                    0x82U

#define SD3078_STATUS_RTC_FIRST_POWER_ON    (1U << 0)
#define SD3078_STATUS_BATTERY_MODE          (1U << 1)
#define SD3078_STATUS_BATTERY_LOW           (1U << 3)
#define SD3078_STATUS_COUNTDOWN_ALARM       (1U << 4)
#define SD3078_STATUS_ALARM                 (1U << 5)
#define SD3078_STATUS_OSC_STOP              (1U << 6)

typedef enum
{
    SD3078_OK = 0,
    SD3078_ERROR = -1,
    SD3078_EINVAL = -2,
} sd3078_result_t;

typedef struct
{
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t weekday;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
} sd3078_time_t;

typedef struct
{
    uint8_t enable_charge;
    uint8_t charge_value;
} sd3078_config_t;

sd3078_result_t sd3078_init(soft_i2c_bus_t *bus, const sd3078_config_t *config);
sd3078_result_t sd3078_get_time(soft_i2c_bus_t *bus, sd3078_time_t *time);
sd3078_result_t sd3078_set_time(soft_i2c_bus_t *bus, const sd3078_time_t *time);
sd3078_result_t sd3078_get_status(soft_i2c_bus_t *bus, uint8_t *status);
sd3078_result_t sd3078_clear_status_flags(soft_i2c_bus_t *bus);
sd3078_result_t sd3078_read_temperature_raw(soft_i2c_bus_t *bus, int8_t *temperature);
sd3078_result_t sd3078_read_temperature_celsius(soft_i2c_bus_t *bus, int8_t *temperature);
sd3078_result_t sd3078_read_temperature_celsius_x10(soft_i2c_bus_t *bus, int16_t *temperature_x10);
sd3078_result_t sd3078_read_battery_raw(soft_i2c_bus_t *bus, uint16_t *battery);
sd3078_result_t sd3078_read_battery_mv(soft_i2c_bus_t *bus, uint16_t *battery_mv);
sd3078_result_t sd3078_read_id(soft_i2c_bus_t *bus, uint8_t id[8]);
bool sd3078_time_is_valid(const sd3078_time_t *time);

#ifdef __cplusplus
}
#endif

#endif
