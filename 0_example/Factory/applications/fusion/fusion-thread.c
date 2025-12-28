/*
 * Copyright (c) 2024-2025 LCKFB-YZH
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Description: 
 * Integrates ICM-42688 driver with xioTechnologies/Fusion library (v2.x compatible)
 * Added Static Offset Pre-loading.
 */

#include <rtthread.h>
#include <rtdevice.h>
#include <math.h>
#include <stdlib.h> // for abs()

/* 引入我们之前的驱动 */
#include "icm42688.h"
#include "icm42688_config.h"

/* 引入 Fusion 库头文件 */
#include "Fusion.h"
// 注意：需要确认 FusionOffset.h 中结构体定义是否可见，通常是可见的。
// 如果是私有定义，可能需要使用方案三（通过多次 Update 快速收敛）

/* 配置采样率：建议 100Hz 或 200Hz */
#define SAMPLE_RATE_HZ      100

/*
 * 预设零偏值 (单位需与 imu 读取单位一致，通常为 dps)
 * 实际工程中，这些值应该保存在 Flash/EEPROM 中，上电读取
 */
#define GYRO_OFFSET_X       0.992423f // 替换为你实测的 X 轴零偏
#define GYRO_OFFSET_Y       0.122867f // 替换为你实测的 Y 轴零偏
#define GYRO_OFFSET_Z       0.542232f // 替换为你实测的 Z 轴零偏

/* 静态对象 */
static struct icm42688_dev s_icm = {
    .spi_bus_name = ICM42688_SPI_BUS_NAME,
    .spi_dev_name = ICM42688_SPI_DEVICE_NAME,
    .cs_pin       = ICM42688_CS_PIN,
};

/* Fusion 算法对象 */
static FusionAhrs s_ahrs;
static FusionOffset s_offset;

rt_thread_t tid_fusion = RT_NULL;

/* 辅助打印宏 */
#define PR_FLT(x)  (int)(x), abs((int)((x - (int)(x)) * 100))
#define PR_FLT_6(x)  (int)(x), abs((int)((x - (int)(x)) * 1000000))

/**
 * @brief 手动设置 Fusion 算法的初始零偏
 * @note  这是对 FusionOffset 内部成员的直接操作，前提是 FusionOffset 结构体定义在头文件中可见
 */
static void set_initial_gyro_offset(float x_bias, float y_bias, float z_bias)
{
    /*
     * 警告：这里直接访问了 FusionOffset 的内部成员 gyroscopeOffset。
     * 在 Fusion v2.x 的标准实现中，结构体定义通常在 FusionOffset.h 中。
     */
    s_offset.gyroscopeOffset.axis.x = x_bias;
    s_offset.gyroscopeOffset.axis.y = y_bias;
    s_offset.gyroscopeOffset.axis.z = z_bias;

    rt_kprintf("[Fusion] Pre-loaded Gyro Offset: X: %d.%03d, Y: %d.%03d, Z: %d.%03d\n",
               PR_FLT(x_bias), PR_FLT(y_bias), PR_FLT(z_bias));
}

FusionEuler euler;

static void fusion_thread_entry(void *parameter)
{
    /* 1. 初始化硬件 */
    if (icm42688_init(&s_icm) != RT_EOK)
    {
        rt_kprintf("[Fusion] Sensor init failed!\n");
        return;
    }

    icm42688_set_gyro_config(&s_icm, ICM42688_GYRO_FSR_2000DPS, ICM42688_ODR_100HZ);
    icm42688_set_accel_config(&s_icm, ICM42688_ACCEL_FSR_8G, ICM42688_ODR_100HZ);

    /* 2. 初始化算法 */
    FusionAhrsInitialise(&s_ahrs);
    FusionOffsetInitialise(&s_offset, SAMPLE_RATE_HZ);

    /* ==================== 关键修改：设置初始零偏 ==================== */
    /*
     * 场景 A: 如果你有保存的校准参数，在这里加载。
     * 场景 B: 也可以在上电前几秒做一次快速均值计算来代替下面的硬编码。
     */
    set_initial_gyro_offset(GYRO_OFFSET_X, GYRO_OFFSET_Y, GYRO_OFFSET_Z);
    /* ============================================================== */

    rt_tick_t last_tick = rt_tick_get();
    rt_kprintf("[Fusion] Algorithm running at %d Hz...\n", SAMPLE_RATE_HZ);

    while (1)
    {
        rt_tick_t now_tick = rt_tick_get();
        float dt = (float)(now_tick - last_tick) / RT_TICK_PER_SECOND;

        if (dt < (1.0f / SAMPLE_RATE_HZ))
        {
            rt_thread_mdelay(1);
            continue;
        }
        last_tick = now_tick;

        float acc[3], gyr[3], temp;
        if (icm42688_read_phy(&s_icm, acc, gyr, &temp) != RT_EOK)
        {
            rt_thread_mdelay(5);
            continue;
        }

        /* 构造 Gyro 向量 */
        FusionVector gyroscope;
        gyroscope.axis.x = gyr[0];
        gyroscope.axis.y = gyr[1];
        gyroscope.axis.z = gyr[2];

        /* 构造 Accel 向量 */
        FusionVector accelerometer;
        accelerometer.axis.x = acc[0];
        accelerometer.axis.y = acc[1];
        accelerometer.axis.z = acc[2];

        /* 零偏校准 */
        /*
         * FusionOffsetUpdate 会根据运动状态动态调整 s_offset 内部的值。
         * 如果我们前面已经设置了初始值，这里就会在初始值的基础上微调，
         * 而不是从 0 开始漫长的收敛。
         */
        gyroscope = FusionOffsetUpdate(&s_offset, gyroscope);

        /* 算法更新 */
        FusionAhrsUpdateNoMagnetometer(&s_ahrs, gyroscope, accelerometer, dt);

        /* 获取欧拉角 */
        FusionQuaternion quat = FusionAhrsGetQuaternion(&s_ahrs);
        euler = FusionQuaternionToEuler(quat);


        /* 打印 */
        static int print_cnt = 0;
        if (print_cnt++ > (SAMPLE_RATE_HZ / 100)) // 修改为 100Hz 打印频率，方便观察
        {
            print_cnt = 0;
            // rt_kprintf("RPY:%d.%06d, %d.%06d, %d.%06d, %d.%06d, %d.%06d, %d.%06d\n",
            //            PR_FLT_6(euler.angle.roll),
            //            PR_FLT_6(euler.angle.pitch),
            //            PR_FLT_6(euler.angle.yaw),
            //            /* 打印当前使用的零偏值，验证是否生效 */
            //            PR_FLT_6(s_offset.gyroscopeOffset.axis.x),
            //            PR_FLT_6(s_offset.gyroscopeOffset.axis.y),
            //            PR_FLT_6(s_offset.gyroscopeOffset.axis.z)
            //            );
            // rt_kprintf("Q:%d.%06d, %d.%06d, %d.%06d, %d.%06d\n",
            //            PR_FLT_6(quat.element.w),
            //            PR_FLT_6(quat.element.x),
            //            PR_FLT_6(quat.element.y),
            //            PR_FLT_6(quat.element.z));
        }
    }
}

int start_fusion(void)
{
    if (tid_fusion != RT_NULL)
    {
        rt_kprintf("Fusion thread is already running!\n");
        return -1;
    }

    tid_fusion = rt_thread_create("ahrs",
                                  fusion_thread_entry, RT_NULL,
                                  1024,
                                  20, 10);
    
    if (tid_fusion != RT_NULL)
    {
        rt_thread_startup(tid_fusion);
    }
    return 0;
}

INIT_APP_EXPORT(start_fusion); // 自动初始化，上电自动运行
// MSH_CMD_EXPORT(start_fusion, Start ICM42688 Fusion AHRS);