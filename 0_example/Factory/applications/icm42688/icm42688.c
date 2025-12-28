/*
 * Copyright (c) 2024-2025 LCKFB-YZH
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2025-11-25     LCKFB-YZH    Optimized for ODR and FSR configuration
 */

#include "icm42688.h"

/* 调试日志配置 */
#define LOG_TAG    "icm42688"
#define LOG_LVL    LOG_LVL_INFO
#include <rtdbg.h>

/* SPI 配置 */
#define ICM42688_SPI_MAX_HZ     (10 * 1000 * 1000) /* 10MHz */
#define ICM42688_SPI_MODE       (RT_SPI_MASTER | RT_SPI_MODE_3 | RT_SPI_MSB)

/* ================= 内部 SPI 辅助函数 ================= */

static rt_err_t icm42688_spi_read(struct rt_spi_device *spi, rt_uint8_t reg, rt_uint8_t *buf, rt_size_t len)
{
    rt_uint8_t addr = reg | 0x80U; /* 读操作：bit7=1 */
    return rt_spi_send_then_recv(spi, &addr, 1, buf, len);
}

static rt_err_t icm42688_spi_write(struct rt_spi_device *spi, rt_uint8_t reg, rt_uint8_t val)
{
    rt_uint8_t tx[2] = { (rt_uint8_t)(reg & 0x7FU), val }; /* 写操作：bit7=0 */
    return rt_spi_send(spi, tx, sizeof(tx)) == sizeof(tx) ? RT_EOK : -RT_ERROR;
}

static rt_err_t icm42688_rd8(struct rt_spi_device *spi, rt_uint8_t reg, rt_uint8_t *val)
{
    return icm42688_spi_read(spi, reg, val, 1);
}

static rt_err_t icm42688_wr8(struct rt_spi_device *spi, rt_uint8_t reg, rt_uint8_t val)
{
    return icm42688_spi_write(spi, reg, val);
}

/**
 * @brief 寄存器位段修改函数 (Read-Modify-Write)
 * 用于安全地修改寄存器中的特定位，而不影响其他位
 */
static rt_err_t icm42688_update_reg(struct rt_spi_device *spi, rt_uint8_t reg, rt_uint8_t mask, rt_uint8_t val)
{
    rt_uint8_t temp;
    if (icm42688_rd8(spi, reg, &temp) != RT_EOK)
        return -RT_ERROR;

    temp &= ~mask;        // 清除掩码对应的位
    temp |= (val & mask); // 设置新值

    return icm42688_wr8(spi, reg, temp);
}

/* ================= 配置功能实现 ================= */

/**
 * @brief 配置加速度计 (FSR & ODR)
 */
int icm42688_set_accel_config(struct icm42688_dev *dev, icm42688_accel_fsr_t fsr, icm42688_odr_t odr)
{
    if (!dev || !dev->spi) return -RT_ERROR;

    /* 
     * ACCEL_CONFIG0 (0x50)
     * Bit[7:5] = ACCEL_UI_FS_SEL (FSR)
     * Bit[3:0] = ACCEL_ODR
     * 注意：手册中 FS_SEL 通常在 [7:5] 或 [6:5]，ICM42688 为 [7:5]
     */
    rt_uint8_t reg_val = (fsr << 5) | (odr & 0x0F);
    rt_uint8_t mask = 0xE0 | 0x0F; // Mask bits 7-5 and 3-0

    rt_err_t ret = icm42688_update_reg(dev->spi, ICM42688_REG_ACCEL_CONFIG0, mask, reg_val);
    if (ret != RT_EOK) return ret;

    /* 更新结构体中的灵敏度，便于物理值转换 */
    switch (fsr)
    {
        case ICM42688_ACCEL_FSR_16G: dev->accel_sensitivity = 2048.0f; break;
        case ICM42688_ACCEL_FSR_8G:  dev->accel_sensitivity = 4096.0f; break;
        case ICM42688_ACCEL_FSR_4G:  dev->accel_sensitivity = 8192.0f; break;
        case ICM42688_ACCEL_FSR_2G:  dev->accel_sensitivity = 16384.0f; break;
        default: dev->accel_sensitivity = 2048.0f; break;
    }

    LOG_D("Accel Config: FSR=%d, ODR=%d, Sens=%.1f", fsr, odr, dev->accel_sensitivity);
    return RT_EOK;
}

/**
 * @brief 配置陀螺仪 (FSR & ODR)
 */
int icm42688_set_gyro_config(struct icm42688_dev *dev, icm42688_gyro_fsr_t fsr, icm42688_odr_t odr)
{
    if (!dev || !dev->spi) return -RT_ERROR;

    /* 
     * GYRO_CONFIG0 (0x4F)
     * Bit[7:5] = GYRO_UI_FS_SEL
     * Bit[3:0] = GYRO_ODR
     */
    rt_uint8_t reg_val = (fsr << 5) | (odr & 0x0F);
    rt_uint8_t mask = 0xE0 | 0x0F;

    rt_err_t ret = icm42688_update_reg(dev->spi, ICM42688_REG_GYRO_CONFIG0, mask, reg_val);
    if (ret != RT_EOK) return ret;

    /* 更新结构体中的灵敏度 */
    switch (fsr)
    {
        case ICM42688_GYRO_FSR_2000DPS: dev->gyro_sensitivity = 16.4f; break;
        case ICM42688_GYRO_FSR_1000DPS: dev->gyro_sensitivity = 32.8f; break;
        case ICM42688_GYRO_FSR_500DPS:  dev->gyro_sensitivity = 65.5f; break;
        case ICM42688_GYRO_FSR_250DPS:  dev->gyro_sensitivity = 131.0f; break;
        case ICM42688_GYRO_FSR_125DPS:  dev->gyro_sensitivity = 262.0f; break;
        case ICM42688_GYRO_FSR_62DPS:   dev->gyro_sensitivity = 524.3f; break;
        case ICM42688_GYRO_FSR_31DPS:   dev->gyro_sensitivity = 1048.6f; break;
        case ICM42688_GYRO_FSR_15DPS:   dev->gyro_sensitivity = 2097.2f; break;
        default: dev->gyro_sensitivity = 16.4f; break;
    }

    LOG_D("Gyro Config: FSR=%d, ODR=%d, Sens=%.1f", fsr, odr, dev->gyro_sensitivity);
    return RT_EOK;
}

/* ================= 初始化与挂载 ================= */

int icm42688_attach(const char *spi_bus, const char *dev_name, rt_base_t cs_pin)
{
    struct rt_spi_device *spi_device = (struct rt_spi_device *)rt_malloc(sizeof(struct rt_spi_device));
    if (spi_device == RT_NULL)
    {
        LOG_E("malloc rt_spi_device failed");
        return -RT_ENOMEM;
    }

    rt_err_t res = rt_spi_bus_attach_device_cspin(spi_device, dev_name, spi_bus, cs_pin, RT_NULL);
    if (res != RT_EOK)
    {
        LOG_E("attach %s on %s failed", dev_name, spi_bus);
        rt_free(spi_device);
        return res;
    }

    struct rt_spi_configuration cfg;
    cfg.data_width = 8;
    cfg.mode = ICM42688_SPI_MODE;
    cfg.max_hz = ICM42688_SPI_MAX_HZ;

    res = rt_spi_configure(spi_device, &cfg);
    if (res != RT_EOK)
    {
        LOG_E("spi configure failed");
        return res;
    }

    LOG_I("Device %s attached on %s", dev_name, spi_bus);
    return RT_EOK;
}

int icm42688_init(struct icm42688_dev *dev)
{
    if (!dev) return -RT_ERROR;

    /* 查找设备；若未挂载则自动挂载 */
    struct rt_spi_device *spi_dev = (struct rt_spi_device *)rt_device_find(dev->spi_dev_name);
    if (!spi_dev)
    {
        if (icm42688_attach(dev->spi_bus_name, dev->spi_dev_name, dev->cs_pin) != RT_EOK)
        {
            return -RT_ERROR;
        }
        spi_dev = (struct rt_spi_device *)rt_device_find(dev->spi_dev_name);
        if (!spi_dev) return -RT_ERROR;
    }
    dev->spi = spi_dev;

    /* 1. 切换到 Bank 0 */
    icm42688_wr8(dev->spi, ICM42688_REG_BANK_SEL, 0x00);

    /* 2. 软件复位 */
    icm42688_wr8(dev->spi, ICM42688_REG_DEVICE_CONFIG, 0x01);
    rt_thread_mdelay(10);

    /* 3. 检查 WHO_AM_I */
    rt_uint8_t who = 0;
    if (icm42688_rd8(dev->spi, ICM42688_REG_WHO_AM_I, &who) != RT_EOK)
    {
        LOG_E("SPI communication failed");
        return -RT_ERROR;
    }
    LOG_I("WHO_AM_I = 0x%02X", who);
    if (who != ICM42688_WHO_AM_I_VAL)
    {
        LOG_W("Unexpected Device ID (Expect 0x%02X)", ICM42688_WHO_AM_I_VAL);
    }

    /* 4. 开启传感器 (Low Noise Mode: Accel+Gyro) */
    /* PWR_MGMT0: Gyro Mode=11(LN), Accel Mode=11(LN) -> 0x0F */
    icm42688_wr8(dev->spi, ICM42688_REG_PWR_MGMT0, 0x0F);
    rt_thread_mdelay(50); // 等待传感器启动稳定

    /* 5. 设置默认配置 */
    /* 默认: Accel ±16g, 1kHz | Gyro ±2000dps, 1kHz */
    icm42688_set_accel_config(dev, ICM42688_ACCEL_FSR_8G, ICM42688_ODR_1KHZ);
    icm42688_set_gyro_config(dev, ICM42688_GYRO_FSR_2000DPS, ICM42688_ODR_1KHZ);

    LOG_I("ICM42688 Init Success");
    return RT_EOK;
}

/* ================= 数据读取 ================= */

/* 原始数据读取 */
int icm42688_read_raw(struct icm42688_dev *dev, int16_t accel[3], int16_t gyro[3], int16_t *temp)
{
    if (!dev || !dev->spi) return -RT_ERROR;

    /* 从 TEMP_DATA1 开始连续读取 14 字节: Temp(2) + Accel(6) + Gyro(6) */
    rt_uint8_t buf[14] = {0};
    if (icm42688_spi_read(dev->spi, ICM42688_REG_TEMP_DATA1, buf, sizeof(buf)) != RT_EOK)
    {
        return -RT_ERROR;
    }
    /* 大端模式合并数据 */
    if (temp)  *temp  = (int16_t)((buf[0] << 8) | buf[1]);
    if (accel)
    {
        accel[0] = (int16_t)((buf[2] << 8) | buf[3]);
        accel[1] = (int16_t)((buf[4] << 8) | buf[5]);
        accel[2] = (int16_t)((buf[6] << 8) | buf[7]);
    }
    if (gyro)
    {
        gyro[0] = (int16_t)((buf[8]  << 8) | buf[9]);
        gyro[1] = (int16_t)((buf[10] << 8) | buf[11]);
        gyro[2] = (int16_t)((buf[12] << 8) | buf[13]);
    }
    return RT_EOK;
}

/* 物理量读取 (浮点数) */
int icm42688_read_phy(struct icm42688_dev *dev, float accel[3], float gyro[3], float *temp)
{
    int16_t raw_acc[3], raw_gyr[3], raw_temp;
    
    if (icm42688_read_raw(dev, raw_acc, raw_gyr, &raw_temp) != RT_EOK)
        return -RT_ERROR;

    if (accel)
    {
        accel[0] = (float)raw_acc[0] / dev->accel_sensitivity;
        accel[1] = (float)raw_acc[1] / dev->accel_sensitivity;
        accel[2] = (float)raw_acc[2] / dev->accel_sensitivity;
    }

    if (gyro)
    {
        gyro[0] = (float)raw_gyr[0] / dev->gyro_sensitivity;
        gyro[1] = (float)raw_gyr[1] / dev->gyro_sensitivity;
        gyro[2] = (float)raw_gyr[2] / dev->gyro_sensitivity;
    }

    if (temp)
    {
        /* 温度公式: (Temp_Raw / 132.48) + 25 */
        *temp = ((float)raw_temp / 132.48f) + 25.0f;
    }

    return RT_EOK;
}