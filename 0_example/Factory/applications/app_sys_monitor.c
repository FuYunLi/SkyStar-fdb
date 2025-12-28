/*
 * Copyright (c) 2025, LCKFB-YZH
 * System Monitor Task - Network & Hardware Status Display
 */

#include <rtthread.h>
#include <rtdevice.h>
#include <board.h>
#include <arpa/inet.h>
#include <netdev.h>
#include <stdio.h>

#include "st7789.h"
#include "i2c_factory_scan.h"
#include "Fusion.h"

/* ================= 配置区域 ================= */
#define MONITOR_THREAD_STACK_SIZE   4096
#define MONITOR_THREAD_PRIORITY     20
#define MONITOR_THREAD_TIMESLICE    10

#define DISPLAY_SPI_BUS_NAME        "spi1"
#define SCAN_I2C_BUS_NAME           "i2c1"

/* 硬件设备定义 */
#define ENCODER_DEV_NAME            "pulse4"
#define POT_ADC_DEV_NAME            "adc1"
#define POT_ADC_CHANNEL             10

/* 刷新控制 */
#define REFRESH_RATE_HZ             10
#define SLOW_TASK_DIVIDER           10
#define REFRESH_PERIOD_MS           (1000 / REFRESH_RATE_HZ)

/* ADC 滤波配置 */
#define FILTER_SHIFT                3        // k=3 => (7/8)历史 + (1/8)新值

/* 外部变量引用 */
extern FusionEuler euler;

/* 本地维护的待检测设备列表 */
typedef struct
{
    const char *name;
    uint8_t addr;
} monitor_dev_item_t;

static const monitor_dev_item_t monitor_dev_list[] =
{
    { "ES8388 (Audio)", 0x10 },
    { "PCA9555 (IO)",   0x20 },
    { "SD3078 (RTC)",   0x32 },
    { "AHT20 (Humid)",  0x38 },
    { "INA226 (Pwr)",   0x40 },
    { "AT24C02 (EE)",   0x50 },
};

/* ================= ADC 单通道通用滤波逻辑 ================= */
/*
 * 一阶滞后滤波（IIR低通）通用单通道状态
 * Y(n) = ( Y(n-1) * (2^k - 1) + X(n) ) / 2^k
 * 用位移实现：((history<<k) - history + x) >> k
 */
typedef struct
{
    rt_uint32_t history;
    rt_bool_t   first_run;
} adc_filter_1p_state_t;

/* 初始化/复位滤波器状态 */
static void adc_filter_1p_reset(adc_filter_1p_state_t *st)
{
    if (!st) return;
    st->history   = 0;
    st->first_run = RT_TRUE;
}

/* 单通道滤波计算：传入 state 和新采样值，返回滤波结果 */
static rt_uint32_t adc_filter_1p_calc(adc_filter_1p_state_t *st, rt_uint32_t new_value)
{
    if (!st) return new_value;

    /* 首次运行：直接锁定到当前值，避免从0爬升 */
    if (st->first_run == RT_TRUE)
    {
        st->history = new_value;
        st->first_run = RT_FALSE;
        return new_value;
    }

    rt_uint32_t history = st->history;
    rt_uint32_t result  = ((history << FILTER_SHIFT) - history + new_value) >> FILTER_SHIFT;

    st->history = result;
    return result;
}

/* ================= 辅助函数 ================= */

static void draw_separator(uint16_t y)
{
    st7789_draw_line(0, y, st7789_width(), y, ST7789_COLOR_GRAY);
}
/**
 * @brief 显示线程入口
 */
static void sys_monitor_entry(void *parameter)
{
    /* 1. 初始化屏幕 */
    st7789_init(DISPLAY_SPI_BUS_NAME);
    st7789_clear(ST7789_COLOR_BLACK);

    /* 2. 初始化/打开外设 */

    /* 编码器 Pulse4 */
    rt_device_t encoder_dev = rt_device_find(ENCODER_DEV_NAME);
    if (encoder_dev)
    {
        rt_device_open(encoder_dev, RT_DEVICE_OFLAG_RDONLY);
    }
    else
    {
        rt_kprintf("[SysMon] Err: Can't find %s\n", ENCODER_DEV_NAME);
    }

    /* 电位器 ADC */
    rt_adc_device_t adc_dev = (rt_adc_device_t)rt_device_find(POT_ADC_DEV_NAME);
    if (adc_dev)
    {
        rt_adc_enable(adc_dev, POT_ADC_CHANNEL);
    }
    else
    {
        rt_kprintf("[SysMon] Err: Can't find %s\n", POT_ADC_DEV_NAME);
    }

    /* 2.1 初始化电位器滤波器实例（单通道） */
    adc_filter_1p_state_t pot_filter;
    adc_filter_1p_reset(&pot_filter);

    /* 3. 绘制静态 UI 框架 */
    st7789_draw_string(10, 5, "SYSTEM MONITOR", ST7789_COLOR_YELLOW, ST7789_COLOR_BLACK, 2);
    draw_separator(25);

    st7789_draw_string(5, 30, "Roll :", ST7789_COLOR_CYAN, ST7789_COLOR_BLACK, 2);
    st7789_draw_string(5, 50, "Pitch:", ST7789_COLOR_CYAN, ST7789_COLOR_BLACK, 2);
    st7789_draw_string(5, 70, "Yaw  :", ST7789_COLOR_CYAN, ST7789_COLOR_BLACK, 2);

    draw_separator(90);

    st7789_draw_string(5, 95, "ENC:", ST7789_COLOR_ORANGE, ST7789_COLOR_BLACK, 2);
    st7789_draw_string(120, 95, "POT:", ST7789_COLOR_ORANGE, ST7789_COLOR_BLACK, 2);

    draw_separator(115);

    st7789_draw_string(5, 120, "Net:", ST7789_COLOR_WHITE, ST7789_COLOR_BLACK, 2);
    st7789_draw_string(5, 145, "I2C List:", ST7789_COLOR_WHITE, ST7789_COLOR_BLACK, 2);

    /* 临时变量 */
    char str_buf[32];
    i2c_scan_result_t scan_res = {0};
    int32_t encoder_count = 0;
    uint32_t raw_adc = 0;
    uint32_t filter_adc = 0;

    uint32_t loop_counter = 0;

    while (1)
    {
        /* ================= 10Hz 快速刷新区域 (IMU, ENC, POT) ================= */

        st7789_show_float(80, 30, euler.angle.roll, 3, 3, ST7789_COLOR_WHITE, ST7789_COLOR_BLACK, 2);
        st7789_show_float(80, 50, euler.angle.pitch, 3, 3, ST7789_COLOR_WHITE, ST7789_COLOR_BLACK, 2);
        st7789_show_float(80, 70, euler.angle.yaw, 3, 3, ST7789_COLOR_WHITE, ST7789_COLOR_BLACK, 2);

        /* 2. 更新编码器显示 */
        if (encoder_dev)
        {
            rt_device_read(encoder_dev, 0, &encoder_count, 1);
            snprintf(str_buf, sizeof(str_buf), "%-5d", encoder_count);
            st7789_draw_string(55, 95, str_buf, ST7789_COLOR_WHITE, ST7789_COLOR_BLACK, 2);
        }

        /* 3. 更新电位器显示 (带滤波) */
        if (adc_dev)
        {
            /* 保守做法：确保通道已使能 */
            rt_adc_enable(adc_dev, POT_ADC_CHANNEL);
            rt_hw_us_delay(10);

            raw_adc = rt_adc_read(adc_dev, POT_ADC_CHANNEL);

            /* 单通道通用滤波 */
            filter_adc = adc_filter_1p_calc(&pot_filter, raw_adc);

            snprintf(str_buf, sizeof(str_buf), "%-4d", filter_adc);
            st7789_draw_string(170, 95, str_buf, ST7789_COLOR_WHITE, ST7789_COLOR_BLACK, 2);
        }

        /* ================= 1Hz 慢速刷新区域 (Net, I2C) ================= */
        if (loop_counter++ % SLOW_TASK_DIVIDER == 0)
        {
            struct netdev *net = netdev_get_first_by_flags(NETDEV_FLAG_LINK_UP);
            uint16_t ip_color = ST7789_COLOR_RED;

            if (net)
            {
                if (netdev_is_link_up(net))
                {
                    if (!ip_addr_isany(&(net->ip_addr)))
                    {
                        snprintf(str_buf, sizeof(str_buf), "%s", inet_ntoa(net->ip_addr));
                        ip_color = ST7789_COLOR_GREEN;
                    }
                    else
                    {
                        snprintf(str_buf, sizeof(str_buf), "Wait DHCP...");
                        ip_color = ST7789_COLOR_YELLOW;
                    }
                }
                else
                {
                    snprintf(str_buf, sizeof(str_buf), "Disconnected");
                    ip_color = ST7789_COLOR_RED;
                }
            }
            else
            {
                snprintf(str_buf, sizeof(str_buf), "No NetDev----");
                ip_color = ST7789_COLOR_RED;
            }

            st7789_draw_string(55, 120, str_buf, ip_color, ST7789_COLOR_BLACK, 2);

            /* 5. I2C 设备扫描 */
            if (i2c_scan_bus(SCAN_I2C_BUS_NAME, &scan_res) != RT_EOK)
            {
                st7789_draw_string(120, 145, "BusErr", ST7789_COLOR_RED, ST7789_COLOR_BLACK, 2);
            }
            else
            {
                uint16_t cur_y = 165;
                for (int i = 0; i < (int)(sizeof(monitor_dev_list)/sizeof(monitor_dev_list[0])); i++)
                {
                    if (cur_y > st7789_height() - 16) break;

                    const monitor_dev_item_t *item = &monitor_dev_list[i];

                    st7789_draw_string(10, cur_y, item->name, ST7789_COLOR_WHITE, ST7789_COLOR_BLACK, 2);

                    if (I2C_SCAN_IS_DEV_PRESENT(scan_res, item->addr))
                    {
                        st7789_draw_string(180, cur_y, "OK ", ST7789_COLOR_GREEN, ST7789_COLOR_BLACK, 2);
                    }
                    else
                    {
                        st7789_draw_string(180, cur_y, "ERR", ST7789_COLOR_RED, ST7789_COLOR_BLACK, 2);
                    }
                    cur_y += 20;
                }
            }
        }

        rt_thread_mdelay(REFRESH_PERIOD_MS);

    }
}

rt_thread_t sys_mon_tid;

/**
 * @brief 启动系统监控线程
 */
int sys_monitor_init(void)
{
    sys_mon_tid = rt_thread_create("sys_mon",
                                       sys_monitor_entry,
                                       RT_NULL,
                                       MONITOR_THREAD_STACK_SIZE,
                                       MONITOR_THREAD_PRIORITY,
                                       MONITOR_THREAD_TIMESLICE);

    if (sys_mon_tid != RT_NULL)
    {
        rt_thread_startup(sys_mon_tid);
        return RT_EOK;
    }
    return -RT_ERROR;
}
INIT_APP_EXPORT(sys_monitor_init);