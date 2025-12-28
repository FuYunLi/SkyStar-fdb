/*
 * Copyright (c) 2024-2025 LCKFB-YZH
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2025-11-25     LCKFB-YZH    Optimized for ODR and FSR configuration
 */

#ifndef ICM42688_H__
#define ICM42688_H__

#include <rtthread.h>
#include <rtdevice.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ================= 寄存器地址定义 (Bank 0) ================= */
#define ICM42688_REG_DEVICE_CONFIG      0x11
#define ICM42688_REG_DRIVE_CONFIG       0x13
#define ICM42688_REG_INT_CONFIG         0x14
#define ICM42688_REG_FIFO_CONFIG        0x16
#define ICM42688_REG_TEMP_DATA1         0x1D
#define ICM42688_REG_ACCEL_DATA_X1      0x1F
#define ICM42688_REG_GYRO_DATA_X1       0x25
#define ICM42688_REG_INT_STATUS         0x2D
#define ICM42688_REG_FIFO_COUNTH        0x2E
#define ICM42688_REG_FIFO_DATA          0x30
#define ICM42688_REG_SIGNAL_PATH_RESET  0x4B
#define ICM42688_REG_INTF_CONFIG0       0x4C
#define ICM42688_REG_INTF_CONFIG1       0x4D
#define ICM42688_REG_PWR_MGMT0          0x4E
#define ICM42688_REG_GYRO_CONFIG0       0x4F
#define ICM42688_REG_ACCEL_CONFIG0      0x50
#define ICM42688_REG_WHO_AM_I           0x75
#define ICM42688_REG_BANK_SEL           0x76

#define ICM42688_WHO_AM_I_VAL           0x47

/* ================= 配置枚举 ================= */

/**
 * @brief 陀螺仪量程 (Full Scale Range)
 * 数值对应寄存器 GYRO_CONFIG0 [6:5]
 */
typedef enum {
    ICM42688_GYRO_FSR_2000DPS = 0x00,  /* 16.4 LSB/dps */
    ICM42688_GYRO_FSR_1000DPS = 0x01,  /* 32.8 LSB/dps */
    ICM42688_GYRO_FSR_500DPS  = 0x02,  /* 65.5 LSB/dps */
    ICM42688_GYRO_FSR_250DPS  = 0x03,  /* 131 LSB/dps */
    ICM42688_GYRO_FSR_125DPS  = 0x04,  /* 262 LSB/dps */
    ICM42688_GYRO_FSR_62DPS   = 0x05,  /* 524.3 LSB/dps */
    ICM42688_GYRO_FSR_31DPS   = 0x06,  /* 1048.6 LSB/dps */
    ICM42688_GYRO_FSR_15DPS   = 0x07   /* 2097.2 LSB/dps */
} icm42688_gyro_fsr_t;

/**
 * @brief 加速度计量程 (Full Scale Range)
 * 数值对应寄存器 ACCEL_CONFIG0 [6:5]
 */
typedef enum {
    ICM42688_ACCEL_FSR_16G = 0x00,     /* 2048 LSB/g */
    ICM42688_ACCEL_FSR_8G  = 0x01,     /* 4096 LSB/g */
    ICM42688_ACCEL_FSR_4G  = 0x02,     /* 8192 LSB/g */
    ICM42688_ACCEL_FSR_2G  = 0x03      /* 16384 LSB/g */
} icm42688_accel_fsr_t;

/**
 * @brief 输出数据速率 (ODR)
 * 适用于 Accel 和 Gyro，数值对应 CONFIG0 [3:0]
 */
typedef enum {
    ICM42688_ODR_32KHZ = 0x01,  /* LN mode only */
    ICM42688_ODR_16KHZ = 0x02,  /* LN mode only */
    ICM42688_ODR_8KHZ  = 0x03,  /* LN mode only */
    ICM42688_ODR_4KHZ  = 0x04,  /* LN mode only */
    ICM42688_ODR_2KHZ  = 0x05,  /* LN mode only */
    ICM42688_ODR_1KHZ  = 0x06,  /* LN mode only */
    ICM42688_ODR_200HZ = 0x07,
    ICM42688_ODR_100HZ = 0x08,
    ICM42688_ODR_50HZ  = 0x09,
    ICM42688_ODR_25HZ  = 0x0A,
    ICM42688_ODR_12HZ  = 0x0B,
    ICM42688_ODR_500HZ = 0x0F,
} icm42688_odr_t;

/* ================= 设备对象结构体 ================= */
struct icm42688_dev
{
    struct rt_spi_device *spi;
    const char *spi_bus_name;
    const char *spi_dev_name;
    rt_base_t cs_pin;

    /* 内部维护的灵敏度系数，用于物理量转换 */
    float accel_sensitivity; /* LSB/g */
    float gyro_sensitivity;  /* LSB/dps */
};

/* ================= API 接口 ================= */

/* 挂载 SPI 设备 */
int icm42688_attach(const char *spi_bus, const char *dev_name, rt_base_t cs_pin);

/* 初始化设备 */
int icm42688_init(struct icm42688_dev *dev);

/* 配置接口 */
int icm42688_set_accel_config(struct icm42688_dev *dev, icm42688_accel_fsr_t fsr, icm42688_odr_t odr);
int icm42688_set_gyro_config(struct icm42688_dev *dev, icm42688_gyro_fsr_t fsr, icm42688_odr_t odr);

/* 数据读取接口 */
int icm42688_read_raw(struct icm42688_dev *dev, int16_t accel[3], int16_t gyro[3], int16_t *temp);
int icm42688_read_phy(struct icm42688_dev *dev, float accel[3], float gyro[3], float *temp);

#ifdef __cplusplus
}
#endif

#endif /* ICM42688_H__ */