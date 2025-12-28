/*
 * Copyright (c) 2024-2025 LCKFB-YZH
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Note: Test application for ICM-42688 driver
 */

#include <rtthread.h>
#include <rtdevice.h>
#include <stdlib.h>
#include <string.h>

#include "drv_gpio.h"
#include "icm42688.h"
#include "icm42688_config.h"

/* 静态设备对象 */
static struct icm42688_dev s_icm =
{
    .spi          = RT_NULL,
    .spi_bus_name = ICM42688_SPI_BUS_NAME,
    .spi_dev_name = ICM42688_SPI_DEVICE_NAME,
    .cs_pin       = ICM42688_CS_PIN,
    /* 灵敏度系数由 init 函数自动初始化，此处无需赋值 */
};

static int s_icm_inited = 0;

static rt_err_t icm42688_prepare(void)
{
    if (s_icm_inited)
    {
        return RT_EOK;
    }

    /* 1. 初始化设备（内部会自动挂载 SPI） */
    if (icm42688_init(&s_icm) != RT_EOK)
    {
        rt_kprintf("[icm] init failed. Check SPI bus or wiring!\n");
        return -RT_ERROR;
    }

    /* 2. 显式配置工作模式 (可选)
     * 这里我们设置为高灵敏度模式：
     * 加速度：±2g (适合测量重力或微小震动)
     * 陀螺仪：±250dps (适合一般运动)
     * ODR: 200Hz (5ms 间隔)
     */
    icm42688_set_accel_config(&s_icm, ICM42688_ACCEL_FSR_2G, ICM42688_ODR_200HZ);
    icm42688_set_gyro_config(&s_icm, ICM42688_GYRO_FSR_250DPS, ICM42688_ODR_200HZ);

    s_icm_inited = 1;
    rt_kprintf("[icm] init success. Range: +/-2g, +/-250dps, ODR: 200Hz\n");

    return RT_EOK;
}

/* 辅助宏：用于将 float 拆分为 整数部分.小数部分 打印
 * 避免依赖 printf("%f")，因为RT-Thread默认的 libc 不支持【可通过软件包支持】
 */
#define PRINT_FLOAT_3(val)  (int)(val), abs((int)((val - (int)(val)) * 1000))
#define PRINT_FLOAT_2(val)  (int)(val), abs((int)((val - (int)(val)) * 100))

/* 命令：icm42688 [count] [interval_ms] */
int icm42688(int argc, char **argv)
{
    if (argc >= 2 && (!strcmp(argv[1], "-h") || !strcmp(argv[1], "--help")))
    {
        rt_kprintf("Usage:\n");
        rt_kprintf("  icm42688 [count] [interval_ms]\n");
        rt_kprintf("Examples:\n");
        rt_kprintf("  icm42688           # Read once\n");
        rt_kprintf("  icm42688 100 10    # Read 100 times, interval 10ms\n");
        return 0;
    }

    int count = 1;
    int interval_ms = 1000;

    if (argc >= 2) count = atoi(argv[1]);
    if (count < 1) count = 1;

    if (argc >= 3) interval_ms = atoi(argv[2]);
    if (interval_ms < 0) interval_ms = 0;

    /* 确保硬件已初始化 */
    if (icm42688_prepare() != RT_EOK)
    {
        return -1;
    }

    rt_kprintf("Starting read loop (%d times, %d ms)...\n", count, interval_ms);

    for (int i = 0; i < count; i++)
    {
        /* 直接定义 float 变量接收物理值 */
        float accel[3], gyro[3], temp;

        /* 使用新的 read_phy 接口，驱动层自动处理灵敏度转换 */
        if (icm42688_read_phy(&s_icm, accel, gyro, &temp) == RT_EOK)
        {
            /* 打印数据
             * 格式：Temp: 25.12 C, Acc: [0.012 -0.045 0.998] g, Gyro: [1.2 -0.5 0.1] dps
             */
            rt_kprintf("T:%d.%02d C, A:[%d.%03d %d.%03d %d.%03d] g, G:[%d.%02d %d.%02d %d.%02d] dps\n",
                       PRINT_FLOAT_2(temp),
                       PRINT_FLOAT_3(accel[0]), PRINT_FLOAT_3(accel[1]), PRINT_FLOAT_3(accel[2]),
                       PRINT_FLOAT_2(gyro[0]),  PRINT_FLOAT_2(gyro[1]),  PRINT_FLOAT_2(gyro[2]));
        }
        else
        {
            rt_kprintf("[icm] read failed\n");
        }

        /* 延时，最后一次不延时 */
        if (i < count - 1 && interval_ms > 0)
        {
            rt_thread_mdelay(interval_ms);
        }
    }

    return 0;
}

/* 导出到 MSH 命令行 */
MSH_CMD_EXPORT_ALIAS(icm42688, icm42688, "Read ICM-42688 sensor data");