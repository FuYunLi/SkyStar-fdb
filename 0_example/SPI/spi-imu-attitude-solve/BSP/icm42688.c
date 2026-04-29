/*
 * Copyright (c) 2006-2026, LCKFB Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-04-28     LCKFB-YZH    the first version
 */

#include "icm42688.h"

#define ICM42688_REG_DEVICE_CONFIG 0x11U
#define ICM42688_REG_TEMP_DATA1    0x1DU
#define ICM42688_REG_PWR_MGMT0     0x4EU
#define ICM42688_REG_GYRO_CONFIG0  0x4FU
#define ICM42688_REG_ACCEL_CONFIG0 0x50U
#define ICM42688_REG_WHO_AM_I      0x75U
#define ICM42688_REG_BANK_SEL      0x76U

static void icm42688_cs_low(icm42688_device_t *imu)
{
    HAL_GPIO_WritePin(imu->cs_port, imu->cs_pin, GPIO_PIN_RESET);
}

static void icm42688_cs_high(icm42688_device_t *imu)
{
    HAL_GPIO_WritePin(imu->cs_port, imu->cs_pin, GPIO_PIN_SET);
}

static icm42688_status_t icm42688_write_reg(icm42688_device_t *imu, uint8_t reg, uint8_t value)
{
    uint8_t tx[2];
    HAL_StatusTypeDef hal_status;

    tx[0] = (uint8_t)(reg & 0x7FU);
    tx[1] = value;

    icm42688_cs_low(imu);
    hal_status = HAL_SPI_Transmit(imu->hspi, tx, sizeof(tx), imu->timeout_ms);
    icm42688_cs_high(imu);

    if (hal_status == HAL_OK)
    {
        return ICM42688_OK;
    }

    return (hal_status == HAL_TIMEOUT) ? ICM42688_TIMEOUT : ICM42688_ERROR;
}

static icm42688_status_t icm42688_read_regs(icm42688_device_t *imu, uint8_t reg, uint8_t *data, size_t len)
{
    uint8_t addr;
    HAL_StatusTypeDef hal_status;

    if ((data == NULL) && (len != 0U))
    {
        return ICM42688_INVALID_ARG;
    }

    addr = (uint8_t)(reg | 0x80U);

    icm42688_cs_low(imu);
    hal_status = HAL_SPI_Transmit(imu->hspi, &addr, 1U, imu->timeout_ms);
    if (hal_status == HAL_OK)
    {
        hal_status = HAL_SPI_Receive(imu->hspi, data, (uint16_t)len, imu->timeout_ms);
    }
    icm42688_cs_high(imu);

    if (hal_status == HAL_OK)
    {
        return ICM42688_OK;
    }

    return (hal_status == HAL_TIMEOUT) ? ICM42688_TIMEOUT : ICM42688_ERROR;
}

static icm42688_status_t icm42688_update_reg(icm42688_device_t *imu, uint8_t reg, uint8_t mask, uint8_t value)
{
    uint8_t current;
    icm42688_status_t status;

    status = icm42688_read_regs(imu, reg, &current, 1U);
    if (status != ICM42688_OK)
    {
        return status;
    }

    current = (uint8_t)((current & (uint8_t)~mask) | (value & mask));

    return icm42688_write_reg(imu, reg, current);
}

void icm42688_init_handle(icm42688_device_t *imu,
                          SPI_HandleTypeDef *hspi,
                          GPIO_TypeDef *cs_port,
                          uint16_t cs_pin)
{
    if (imu == NULL)
    {
        return;
    }

    imu->hspi = hspi;
    imu->cs_port = cs_port;
    imu->cs_pin = cs_pin;
    imu->timeout_ms = 100U;
    imu->accel_lsb_per_g = 4096.0f;
    imu->gyro_lsb_per_dps = 16.4f;
}

icm42688_status_t icm42688_read_who_am_i(icm42688_device_t *imu, uint8_t *whoami)
{
    if ((imu == NULL) || (whoami == NULL))
    {
        return ICM42688_INVALID_ARG;
    }

    return icm42688_read_regs(imu, ICM42688_REG_WHO_AM_I, whoami, 1U);
}

icm42688_status_t icm42688_set_accel_config(icm42688_device_t *imu,
                                            icm42688_accel_fsr_t fsr,
                                            icm42688_odr_t odr)
{
    icm42688_status_t status;
    uint8_t value;

    if (imu == NULL)
    {
        return ICM42688_INVALID_ARG;
    }

    value = (uint8_t)(((uint8_t)fsr << 5) | ((uint8_t)odr & 0x0FU));
    status = icm42688_update_reg(imu, ICM42688_REG_ACCEL_CONFIG0, 0xEFU, value);
    if (status != ICM42688_OK)
    {
        return status;
    }

    switch (fsr)
    {
    case ICM42688_ACCEL_FSR_16G:
        imu->accel_lsb_per_g = 2048.0f;
        break;

    case ICM42688_ACCEL_FSR_8G:
        imu->accel_lsb_per_g = 4096.0f;
        break;

    case ICM42688_ACCEL_FSR_4G:
        imu->accel_lsb_per_g = 8192.0f;
        break;

    case ICM42688_ACCEL_FSR_2G:
    default:
        imu->accel_lsb_per_g = 16384.0f;
        break;
    }

    return ICM42688_OK;
}

icm42688_status_t icm42688_set_gyro_config(icm42688_device_t *imu,
                                           icm42688_gyro_fsr_t fsr,
                                           icm42688_odr_t odr)
{
    icm42688_status_t status;
    uint8_t value;

    if (imu == NULL)
    {
        return ICM42688_INVALID_ARG;
    }

    value = (uint8_t)(((uint8_t)fsr << 5) | ((uint8_t)odr & 0x0FU));
    status = icm42688_update_reg(imu, ICM42688_REG_GYRO_CONFIG0, 0xEFU, value);
    if (status != ICM42688_OK)
    {
        return status;
    }

    switch (fsr)
    {
    case ICM42688_GYRO_FSR_2000DPS:
        imu->gyro_lsb_per_dps = 16.4f;
        break;

    case ICM42688_GYRO_FSR_1000DPS:
        imu->gyro_lsb_per_dps = 32.8f;
        break;

    case ICM42688_GYRO_FSR_500DPS:
        imu->gyro_lsb_per_dps = 65.5f;
        break;

    case ICM42688_GYRO_FSR_250DPS:
        imu->gyro_lsb_per_dps = 131.0f;
        break;

    case ICM42688_GYRO_FSR_125DPS:
        imu->gyro_lsb_per_dps = 262.0f;
        break;

    case ICM42688_GYRO_FSR_62DPS:
        imu->gyro_lsb_per_dps = 524.3f;
        break;

    case ICM42688_GYRO_FSR_31DPS:
        imu->gyro_lsb_per_dps = 1048.6f;
        break;

    case ICM42688_GYRO_FSR_15DPS:
    default:
        imu->gyro_lsb_per_dps = 2097.2f;
        break;
    }

    return ICM42688_OK;
}

icm42688_status_t icm42688_init(icm42688_device_t *imu)
{
    icm42688_status_t status;
    uint8_t whoami = 0U;

    if ((imu == NULL) || (imu->hspi == NULL) || (imu->cs_port == NULL))
    {
        return ICM42688_INVALID_ARG;
    }

    icm42688_cs_high(imu);
    HAL_Delay(1U);

    status = icm42688_write_reg(imu, ICM42688_REG_BANK_SEL, 0x00U);
    if (status != ICM42688_OK)
    {
        return status;
    }

    status = icm42688_write_reg(imu, ICM42688_REG_DEVICE_CONFIG, 0x01U);
    if (status != ICM42688_OK)
    {
        return status;
    }
    HAL_Delay(10U);

    status = icm42688_read_who_am_i(imu, &whoami);
    if (status != ICM42688_OK)
    {
        return status;
    }
    if (whoami != ICM42688_WHO_AM_I_VALUE)
    {
        return ICM42688_ERROR;
    }

    /* 使能加速度计和陀螺仪的低噪声模式。 */
    status = icm42688_write_reg(imu, ICM42688_REG_PWR_MGMT0, 0x0FU);
    if (status != ICM42688_OK)
    {
        return status;
    }
    HAL_Delay(50U);

    status = icm42688_set_accel_config(imu, ICM42688_ACCEL_FSR_8G, ICM42688_ODR_1KHZ);
    if (status != ICM42688_OK)
    {
        return status;
    }

    status = icm42688_set_gyro_config(imu, ICM42688_GYRO_FSR_2000DPS, ICM42688_ODR_1KHZ);
    if (status != ICM42688_OK)
    {
        return status;
    }

    return ICM42688_OK;
}

icm42688_status_t icm42688_read_raw(icm42688_device_t *imu,
                                    int16_t accel[3],
                                    int16_t gyro[3],
                                    int16_t *temp_raw)
{
    uint8_t buf[14];
    icm42688_status_t status;

    if ((imu == NULL) || (accel == NULL) || (gyro == NULL))
    {
        return ICM42688_INVALID_ARG;
    }

    status = icm42688_read_regs(imu, ICM42688_REG_TEMP_DATA1, buf, sizeof(buf));
    if (status != ICM42688_OK)
    {
        return status;
    }

    /* 数据手册中传感器数据均为高字节在前。 */
    if (temp_raw != NULL)
    {
        *temp_raw = (int16_t)((((uint16_t)buf[0]) << 8) | buf[1]);
    }

    accel[0] = (int16_t)((((uint16_t)buf[2]) << 8) | buf[3]);
    accel[1] = (int16_t)((((uint16_t)buf[4]) << 8) | buf[5]);
    accel[2] = (int16_t)((((uint16_t)buf[6]) << 8) | buf[7]);
    gyro[0] = (int16_t)((((uint16_t)buf[8]) << 8) | buf[9]);
    gyro[1] = (int16_t)((((uint16_t)buf[10]) << 8) | buf[11]);
    gyro[2] = (int16_t)((((uint16_t)buf[12]) << 8) | buf[13]);

    return ICM42688_OK;
}

icm42688_status_t icm42688_read_scaled(icm42688_device_t *imu,
                                       float accel_g[3],
                                       float gyro_dps[3],
                                       float *temp_c)
{
    int16_t accel_raw[3];
    int16_t gyro_raw[3];
    int16_t temp_raw = 0;
    icm42688_status_t status;

    if ((imu == NULL) || (accel_g == NULL) || (gyro_dps == NULL))
    {
        return ICM42688_INVALID_ARG;
    }

    status = icm42688_read_raw(imu, accel_raw, gyro_raw, &temp_raw);
    if (status != ICM42688_OK)
    {
        return status;
    }

    accel_g[0] = (float)accel_raw[0] / imu->accel_lsb_per_g;
    accel_g[1] = (float)accel_raw[1] / imu->accel_lsb_per_g;
    accel_g[2] = (float)accel_raw[2] / imu->accel_lsb_per_g;
    gyro_dps[0] = (float)gyro_raw[0] / imu->gyro_lsb_per_dps;
    gyro_dps[1] = (float)gyro_raw[1] / imu->gyro_lsb_per_dps;
    gyro_dps[2] = (float)gyro_raw[2] / imu->gyro_lsb_per_dps;

    if (temp_c != NULL)
    {
        *temp_c = ((float)temp_raw / 132.48f) + 25.0f;
    }

    return ICM42688_OK;
}

const char *icm42688_status_string(icm42688_status_t status)
{
    switch (status)
    {
    case ICM42688_OK:
        return "OK";

    case ICM42688_ERROR:
        return "ERROR";

    case ICM42688_TIMEOUT:
        return "TIMEOUT";

    case ICM42688_INVALID_ARG:
        return "INVALID_ARG";

    default:
        return "UNKNOWN";
    }
}
