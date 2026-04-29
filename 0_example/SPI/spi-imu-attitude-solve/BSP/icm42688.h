/*
 * Copyright (c) 2006-2026, LCKFB Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-04-28     LCKFB-YZH    the first version
 */

#ifndef __ICM42688_H__
#define __ICM42688_H__

#include "stm32f4xx_hal.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ICM42688_WHO_AM_I_VALUE 0x47U

typedef enum
{
    ICM42688_OK = 0,
    ICM42688_ERROR = -1,
    ICM42688_TIMEOUT = -2,
    ICM42688_INVALID_ARG = -3
} icm42688_status_t;

typedef enum
{
    ICM42688_ACCEL_FSR_16G = 0x00U,
    ICM42688_ACCEL_FSR_8G  = 0x01U,
    ICM42688_ACCEL_FSR_4G  = 0x02U,
    ICM42688_ACCEL_FSR_2G  = 0x03U
} icm42688_accel_fsr_t;

typedef enum
{
    ICM42688_GYRO_FSR_2000DPS = 0x00U,
    ICM42688_GYRO_FSR_1000DPS = 0x01U,
    ICM42688_GYRO_FSR_500DPS  = 0x02U,
    ICM42688_GYRO_FSR_250DPS  = 0x03U,
    ICM42688_GYRO_FSR_125DPS  = 0x04U,
    ICM42688_GYRO_FSR_62DPS   = 0x05U,
    ICM42688_GYRO_FSR_31DPS   = 0x06U,
    ICM42688_GYRO_FSR_15DPS   = 0x07U
} icm42688_gyro_fsr_t;

typedef enum
{
    ICM42688_ODR_32KHZ = 0x01U,
    ICM42688_ODR_16KHZ = 0x02U,
    ICM42688_ODR_8KHZ  = 0x03U,
    ICM42688_ODR_4KHZ  = 0x04U,
    ICM42688_ODR_2KHZ  = 0x05U,
    ICM42688_ODR_1KHZ  = 0x06U,
    ICM42688_ODR_200HZ = 0x07U,
    ICM42688_ODR_100HZ = 0x08U,
    ICM42688_ODR_50HZ  = 0x09U,
    ICM42688_ODR_25HZ  = 0x0AU,
    ICM42688_ODR_12HZ  = 0x0BU,
    ICM42688_ODR_500HZ = 0x0FU
} icm42688_odr_t;

typedef struct icm42688_device
{
    SPI_HandleTypeDef *hspi;
    GPIO_TypeDef *cs_port;
    uint16_t cs_pin;
    uint32_t timeout_ms;
    float accel_lsb_per_g;
    float gyro_lsb_per_dps;
} icm42688_device_t;

void icm42688_init_handle(icm42688_device_t *imu,
                          SPI_HandleTypeDef *hspi,
                          GPIO_TypeDef *cs_port,
                          uint16_t cs_pin);
icm42688_status_t icm42688_init(icm42688_device_t *imu);
icm42688_status_t icm42688_read_who_am_i(icm42688_device_t *imu, uint8_t *whoami);
icm42688_status_t icm42688_set_accel_config(icm42688_device_t *imu,
                                            icm42688_accel_fsr_t fsr,
                                            icm42688_odr_t odr);
icm42688_status_t icm42688_set_gyro_config(icm42688_device_t *imu,
                                           icm42688_gyro_fsr_t fsr,
                                           icm42688_odr_t odr);
icm42688_status_t icm42688_read_raw(icm42688_device_t *imu,
                                    int16_t accel[3],
                                    int16_t gyro[3],
                                    int16_t *temp_raw);
icm42688_status_t icm42688_read_scaled(icm42688_device_t *imu,
                                       float accel_g[3],
                                       float gyro_dps[3],
                                       float *temp_c);
const char *icm42688_status_string(icm42688_status_t status);

#ifdef __cplusplus
}
#endif

#endif /* __ICM42688_H__ */
