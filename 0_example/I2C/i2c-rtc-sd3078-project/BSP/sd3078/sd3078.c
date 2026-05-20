/*
 * Copyright (c) 2006-2026, LCKFB Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-19     LCKFB-YZH    add SD3078 RTC BSP driver
 */
#include "sd3078.h"

#define SD3078_REG_SECOND       0x00U
#define SD3078_REG_CONTROL1     0x0FU
#define SD3078_REG_CONTROL2     0x10U
#define SD3078_REG_CONTROL5     0x1AU
#define SD3078_REG_TEMP         0x16U
#define SD3078_REG_CHARGE       0x18U
#define SD3078_REG_BATTERY      0x1BU
#define SD3078_REG_ID           0x72U

#define SD3078_CTR1_WRTC3       (1U << 7)
#define SD3078_CTR1_OSF         (1U << 6)
#define SD3078_CTR1_INTAF       (1U << 5)
#define SD3078_CTR1_INTDF       (1U << 4)
#define SD3078_CTR1_BLF         (1U << 3)
#define SD3078_CTR1_WRTC2       (1U << 2)
#define SD3078_CTR1_PMF         (1U << 1)
#define SD3078_CTR1_RTCF        (1U << 0)
#define SD3078_CTR1_STATUS_MASK (SD3078_CTR1_OSF | SD3078_CTR1_INTAF | SD3078_CTR1_INTDF | \
                                 SD3078_CTR1_BLF | SD3078_CTR1_PMF | SD3078_CTR1_RTCF)

#define SD3078_CTR2_WRTC1       (1U << 7)
#define SD3078_HOUR_24H_MODE    (1U << 7)
#define SD3078_HOUR_12H_PM      (1U << 5)

static sd3078_result_t sd3078_read(soft_i2c_bus_t *bus, uint8_t reg, uint8_t *buf, uint8_t len)
{
    if ((bus == NULL) || (buf == NULL) || (len == 0U))
    {
        return SD3078_EINVAL;
    }

    if (soft_i2c_mem_read(bus, SD3078_ADDR, reg, buf, len) != 0)
    {
        return SD3078_ERROR;
    }

    return SD3078_OK;
}

static sd3078_result_t sd3078_write(soft_i2c_bus_t *bus, uint8_t reg, const uint8_t *buf, uint8_t len)
{
    if ((bus == NULL) || (buf == NULL) || (len == 0U))
    {
        return SD3078_EINVAL;
    }

    if (soft_i2c_mem_write(bus, SD3078_ADDR, reg, buf, len) != 0)
    {
        return SD3078_ERROR;
    }

    return SD3078_OK;
}

static uint8_t sd3078_dec_to_bcd(uint8_t value)
{
    return (uint8_t)(((value / 10U) << 4) | (value % 10U));
}

static uint8_t sd3078_bcd_to_dec(uint8_t value)
{
    return (uint8_t)(((value >> 4) * 10U) + (value & 0x0FU));
}

static bool sd3078_is_leap_year(uint16_t year)
{
    if ((year % 400U) == 0U)
    {
        return true;
    }

    if ((year % 100U) == 0U)
    {
        return false;
    }

    return ((year % 4U) == 0U);
}

static uint8_t sd3078_days_in_month(uint16_t year, uint8_t month)
{
    static const uint8_t days_table[12] = {31U, 28U, 31U, 30U, 31U, 30U, 31U, 31U, 30U, 31U, 30U, 31U};
    uint8_t days = 0U;

    if ((month < 1U) || (month > 12U))
    {
        return 0U;
    }

    days = days_table[month - 1U];
    if ((month == 2U) && sd3078_is_leap_year(year))
    {
        days = 29U;
    }

    return days;
}

static sd3078_result_t sd3078_enable_write(soft_i2c_bus_t *bus)
{
    uint8_t control = 0U;

    if (sd3078_read(bus, SD3078_REG_CONTROL2, &control, 1U) != SD3078_OK)
    {
        return SD3078_ERROR;
    }
    control |= SD3078_CTR2_WRTC1;
    if (sd3078_write(bus, SD3078_REG_CONTROL2, &control, 1U) != SD3078_OK)
    {
        return SD3078_ERROR;
    }

    if (sd3078_read(bus, SD3078_REG_CONTROL1, &control, 1U) != SD3078_OK)
    {
        return SD3078_ERROR;
    }
    control |= (SD3078_CTR1_WRTC3 | SD3078_CTR1_WRTC2);
    if (sd3078_write(bus, SD3078_REG_CONTROL1, &control, 1U) != SD3078_OK)
    {
        return SD3078_ERROR;
    }

    return SD3078_OK;
}

static sd3078_result_t sd3078_disable_write(soft_i2c_bus_t *bus)
{
    uint8_t control = 0U;
    sd3078_result_t result = SD3078_OK;

    if (sd3078_read(bus, SD3078_REG_CONTROL1, &control, 1U) != SD3078_OK)
    {
        result = SD3078_ERROR;
    }
    else
    {
        control &= (uint8_t)~(SD3078_CTR1_WRTC3 | SD3078_CTR1_WRTC2);
        if (sd3078_write(bus, SD3078_REG_CONTROL1, &control, 1U) != SD3078_OK)
        {
            result = SD3078_ERROR;
        }
    }

    if (sd3078_read(bus, SD3078_REG_CONTROL2, &control, 1U) != SD3078_OK)
    {
        result = SD3078_ERROR;
    }
    else
    {
        control &= (uint8_t)~SD3078_CTR2_WRTC1;
        if (sd3078_write(bus, SD3078_REG_CONTROL2, &control, 1U) != SD3078_OK)
        {
            result = SD3078_ERROR;
        }
    }

    return result;
}

static sd3078_result_t sd3078_write_protected(soft_i2c_bus_t *bus, uint8_t reg, const uint8_t *buf, uint8_t len)
{
    sd3078_result_t result = SD3078_OK;

    if (sd3078_enable_write(bus) != SD3078_OK)
    {
        return SD3078_ERROR;
    }

    result = sd3078_write(bus, reg, buf, len);
    if (sd3078_disable_write(bus) != SD3078_OK)
    {
        result = SD3078_ERROR;
    }

    return result;
}

bool sd3078_time_is_valid(const sd3078_time_t *time)
{
    uint8_t max_day = 0U;

    if (time == NULL)
    {
        return false;
    }

    if ((time->year < 2000U) || (time->year > 2099U))
    {
        return false;
    }

    if ((time->month < 1U) || (time->month > 12U))
    {
        return false;
    }

    max_day = sd3078_days_in_month(time->year, time->month);
    if ((time->day < 1U) || (time->day > max_day))
    {
        return false;
    }

    if ((time->weekday > 6U) || (time->hour > 23U) || (time->minute > 59U) || (time->second > 59U))
    {
        return false;
    }

    return true;
}

sd3078_result_t sd3078_init(soft_i2c_bus_t *bus, const sd3078_config_t *config)
{
    uint8_t status = 0U;
    uint8_t charge = SD3078_CHARGE_2K;

    if (sd3078_get_status(bus, &status) != SD3078_OK)
    {
        return SD3078_ERROR;
    }

    if ((config != NULL) && (config->enable_charge != 0U))
    {
        if (config->charge_value != 0U)
        {
            charge = config->charge_value;
        }

        if (sd3078_write_protected(bus, SD3078_REG_CHARGE, &charge, 1U) != SD3078_OK)
        {
            return SD3078_ERROR;
        }
    }

    return SD3078_OK;
}

sd3078_result_t sd3078_get_time(soft_i2c_bus_t *bus, sd3078_time_t *time)
{
    uint8_t buf[7] = {0};
    uint8_t hour = 0U;

    if (time == NULL)
    {
        return SD3078_EINVAL;
    }

    if (sd3078_read(bus, SD3078_REG_SECOND, buf, sizeof(buf)) != SD3078_OK)
    {
        return SD3078_ERROR;
    }

    time->second = sd3078_bcd_to_dec(buf[0] & 0x7FU);
    time->minute = sd3078_bcd_to_dec(buf[1] & 0x7FU);

    if ((buf[2] & SD3078_HOUR_24H_MODE) != 0U)
    {
        time->hour = sd3078_bcd_to_dec(buf[2] & 0x3FU);
    }
    else
    {
        hour = sd3078_bcd_to_dec(buf[2] & 0x1FU);
        if (hour == 12U)
        {
            hour = 0U;
        }
        if ((buf[2] & SD3078_HOUR_12H_PM) != 0U)
        {
            hour = (uint8_t)(hour + 12U);
        }
        time->hour = hour;
    }

    time->weekday = buf[3] & 0x07U;
    time->day = sd3078_bcd_to_dec(buf[4] & 0x3FU);
    time->month = sd3078_bcd_to_dec(buf[5] & 0x1FU);
    time->year = (uint16_t)(2000U + sd3078_bcd_to_dec(buf[6]));

    if (!sd3078_time_is_valid(time))
    {
        return SD3078_EINVAL;
    }

    return SD3078_OK;
}

sd3078_result_t sd3078_set_time(soft_i2c_bus_t *bus, const sd3078_time_t *time)
{
    uint8_t buf[7] = {0};

    if (!sd3078_time_is_valid(time))
    {
        return SD3078_EINVAL;
    }

    buf[0] = sd3078_dec_to_bcd(time->second);
    buf[1] = sd3078_dec_to_bcd(time->minute);
    buf[2] = (uint8_t)(SD3078_HOUR_24H_MODE | sd3078_dec_to_bcd(time->hour));
    buf[3] = time->weekday;
    buf[4] = sd3078_dec_to_bcd(time->day);
    buf[5] = sd3078_dec_to_bcd(time->month);
    buf[6] = sd3078_dec_to_bcd((uint8_t)(time->year % 100U));

    return sd3078_write_protected(bus, SD3078_REG_SECOND, buf, sizeof(buf));
}

sd3078_result_t sd3078_get_status(soft_i2c_bus_t *bus, uint8_t *status)
{
    uint8_t control = 0U;

    if (status == NULL)
    {
        return SD3078_EINVAL;
    }

    if (sd3078_read(bus, SD3078_REG_CONTROL1, &control, 1U) != SD3078_OK)
    {
        return SD3078_ERROR;
    }

    *status = control & SD3078_CTR1_STATUS_MASK;
    return SD3078_OK;
}

sd3078_result_t sd3078_clear_status_flags(soft_i2c_bus_t *bus)
{
    uint8_t control = 0U;
    sd3078_result_t result = SD3078_OK;

    if (sd3078_enable_write(bus) != SD3078_OK)
    {
        return SD3078_ERROR;
    }

    if (sd3078_read(bus, SD3078_REG_CONTROL1, &control, 1U) != SD3078_OK)
    {
        result = SD3078_ERROR;
    }
    else
    {
        control |= (SD3078_CTR1_WRTC3 | SD3078_CTR1_WRTC2);
        control &= (uint8_t)~(SD3078_CTR1_OSF | SD3078_CTR1_INTAF | SD3078_CTR1_INTDF);
        if (sd3078_write(bus, SD3078_REG_CONTROL1, &control, 1U) != SD3078_OK)
        {
            result = SD3078_ERROR;
        }
    }

    if (sd3078_disable_write(bus) != SD3078_OK)
    {
        result = SD3078_ERROR;
    }

    return result;
}

sd3078_result_t sd3078_read_temperature_raw(soft_i2c_bus_t *bus, int8_t *temperature)
{
    uint8_t value = 0U;

    if (temperature == NULL)
    {
        return SD3078_EINVAL;
    }

    if (sd3078_read(bus, SD3078_REG_TEMP, &value, 1U) != SD3078_OK)
    {
        return SD3078_ERROR;
    }

    *temperature = (int8_t)value;
    return SD3078_OK;
}

sd3078_result_t sd3078_read_temperature_celsius(soft_i2c_bus_t *bus, int8_t *temperature)
{
    return sd3078_read_temperature_raw(bus, temperature);
}

sd3078_result_t sd3078_read_temperature_celsius_x10(soft_i2c_bus_t *bus, int16_t *temperature_x10)
{
    int8_t temperature = 0;

    if (temperature_x10 == NULL)
    {
        return SD3078_EINVAL;
    }

    if (sd3078_read_temperature_celsius(bus, &temperature) != SD3078_OK)
    {
        return SD3078_ERROR;
    }

    *temperature_x10 = (int16_t)temperature * 10;
    return SD3078_OK;
}

sd3078_result_t sd3078_read_battery_raw(soft_i2c_bus_t *bus, uint16_t *battery)
{
    uint8_t control5 = 0U;
    uint8_t value = 0U;

    if (battery == NULL)
    {
        return SD3078_EINVAL;
    }

    if (sd3078_read(bus, SD3078_REG_CONTROL5, &control5, 1U) != SD3078_OK)
    {
        return SD3078_ERROR;
    }

    if (sd3078_read(bus, SD3078_REG_BATTERY, &value, 1U) != SD3078_OK)
    {
        return SD3078_ERROR;
    }

    *battery = (uint16_t)(((control5 & 0x80U) != 0U) ? 0x100U : 0U);
    *battery |= value;
    return SD3078_OK;
}

sd3078_result_t sd3078_read_battery_mv(soft_i2c_bus_t *bus, uint16_t *battery_mv)
{
    uint16_t battery_raw = 0U;

    if (battery_mv == NULL)
    {
        return SD3078_EINVAL;
    }

    if (sd3078_read_battery_raw(bus, &battery_raw) != SD3078_OK)
    {
        return SD3078_ERROR;
    }

    *battery_mv = (uint16_t)(battery_raw * 10U);
    return SD3078_OK;
}

sd3078_result_t sd3078_read_id(soft_i2c_bus_t *bus, uint8_t id[8])
{
    if (id == NULL)
    {
        return SD3078_EINVAL;
    }

    return sd3078_read(bus, SD3078_REG_ID, id, 8U);
}
