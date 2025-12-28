/**
 **************************************************************************************************
 * @file           : hx711_driver.c
 * @author         : LCKFB-YZH
 * @brief          : HX711 a weight sensor driver for RT-Thread.
 * @date           : 2025-12-11
 **************************************************************************************************
 * @attention
 *
 * This driver is designed for RT-Thread and uses its device and pin management system.
 *
 * Pin Configuration:
 *  - DOUT: PB0
 *  - SCLK: PB1
 *
 * Optimization Fixes:
 *  - Replaced software loop timeout with time-based delay to handle -O2/-O3 optimization.
 *  - Added explicit microsecond delays for signal integrity.
 *  - Added critical section (interrupt disable) during readout to prevent sensor reset.
 *
 **************************************************************************************************
 */

#include <rtthread.h>
#include <rtdevice.h>
#include <rthw.h>     // 用于 rt_hw_interrupt_disable/enable
#include <stdlib.h>   // For atoi
#include "drv_gpio.h"

/*========================= 用户配置区 =========================*/

// 定义 HX711 使用的引脚
// 根据您的硬件连接，DOUT -> PB0, SCLK -> PB1
#define HX711_SCK_PIN   GET_PIN(B, 1)  // SCLK 引脚
#define HX711_DOUT_PIN  GET_PIN(B, 0)  // DOUT 引脚

// 读取数据时的采样次数，增加此值可以提高稳定性，但会增加测量时间
#define HX711_SAMPLE_TIMES 3

/*========================= 驱动核心变量 =========================*/

// 皮重值/偏移量：传感器在无负载时读取到的原始值
// 注意：该值通常需要根据实际传感器在上电时进行校准或存储在非易失性存储器中
static long g_hx711_offset = 2675;

// 刻度系数/比例因子：用于将原始值转换为实际重量（克）
static float g_hx711_scale = 211.875f;

// 用于自动打印重量的线程句柄
static rt_thread_t hx711_auto_print_thread = RT_NULL;


/*========================= 核心功能函数 =========================*/

/**
 * @brief   初始化 HX711 相关的 GPIO 引脚
 */
static void hx711_gpio_init(void)
{
    rt_pin_mode(HX711_SCK_PIN, PIN_MODE_OUTPUT);
    rt_pin_mode(HX711_DOUT_PIN, PIN_MODE_INPUT);

    // 初始状态拉低 SCK，确保传感器正常工作
    rt_pin_write(HX711_SCK_PIN, PIN_LOW);
}

/**
 * @brief   从 HX711 读取一个 24 位的原始数据
 * @note    该函数包含临界区保护，不可在中断中调用
 * @return  24位带符号原始数据，读取失败返回 0
 */
static long hx711_read_raw(void)
{
    long raw_data = 0;

    // 1. 等待 DOUT 变低 (数据准备就绪)
    // HX711 数据输出速率通常为 10Hz (100ms) 或 80Hz (12.5ms)
    // 为了应对高优化等级，这里必须使用真实的物理延时，而不是简单的计数器
    rt_uint32_t wait_count = 0;
    while (rt_pin_read(HX711_DOUT_PIN) == PIN_HIGH)
    {
        rt_hw_us_delay(100); // 等待 100us
        wait_count++;
        if (wait_count > 1500) // 1500 * 100us = 150ms
        {
            rt_kprintf("HX711 read timeout (DOUT stays HIGH).\n");
            return 0;
        }
    }

    // 2. 进入临界区
    // HX711 协议规定：如果 SCK 高电平持续时间超过 60us，芯片会进入断电复位模式。
    // 如果此时发生中断，且 ISR 执行时间较长，就会导致读取失败或数据错乱。
    rt_base_t level = rt_hw_interrupt_disable();

    // 3. 读取 24 位数据
    for (int i = 0; i < 24; i++)
    {
        // SCK 拉高
        rt_pin_write(HX711_SCK_PIN, PIN_HIGH);
        rt_hw_us_delay(1); // 延时 1us，确保脉宽 > 0.2us，且不受优化影响

        // 移位
        raw_data = raw_data << 1;

        // SCK 拉低
        rt_pin_write(HX711_SCK_PIN, PIN_LOW);
        rt_hw_us_delay(1); // 延时 1us

        // 读取数据位
        if (rt_pin_read(HX711_DOUT_PIN) == PIN_HIGH)
        {
            raw_data++;
        }
    }

    // 4. 发送第 25 个脉冲 (设置下一次转换的增益为 128)
    rt_pin_write(HX711_SCK_PIN, PIN_HIGH);
    rt_hw_us_delay(1);
    rt_pin_write(HX711_SCK_PIN, PIN_LOW);
    rt_hw_us_delay(1);

    // 5. 退出临界区
    rt_hw_interrupt_enable(level);

    // 6. 数据处理 (24位补码转 32位有符号整型)
    // 如果第 24 位 (0x800000) 为 1，说明是负数，需要符号扩展
    if (raw_data & 0x800000)
    {
        raw_data |= 0xFF000000;
    }

    return raw_data;
}

/**
 * @brief   获取多次采样的平均值，以增加稳定性
 */
static long hx711_get_value(rt_uint8_t times)
{
    long sum = 0;
    // 为了防止溢出，使用 long long 累加（虽然 10 次通常不会溢出，但这是一个好习惯）
    long long sum_buffer = 0;

    for (int i = 0; i < times; i++)
    {
        sum_buffer += hx711_read_raw();
        // 两次读取之间稍微延时，给传感器一点喘息时间
        rt_thread_mdelay(5);
    }

    sum = (long)(sum_buffer / times);
    return sum;
}

/**
 * @brief   去皮操作
 */
void hx711_tare(void)
{
    rt_kprintf("Taring... Do not place anything on the scale.\n");
    // 读取多次平均值作为新的零点偏移
    g_hx711_offset = hx711_get_value(HX711_SAMPLE_TIMES);
    rt_kprintf("Tare complete. Offset is: %ld\n", g_hx711_offset);
}

/**
 * @brief   校准传感器
 */
void hx711_calibrate(int weight_g)
{
    if (weight_g == 0)
    {
        rt_kprintf("Error: Calibration weight cannot be zero.\n");
        return;
    }
    rt_kprintf("Calibrating... Please wait.\n");
    rt_kprintf("Known weight is: %d g\n", weight_g);

    long current_raw = hx711_get_value(HX711_SAMPLE_TIMES);
    rt_kprintf("Current raw value: %ld\n", current_raw);
    rt_kprintf("Current offset: %ld\n", g_hx711_offset);

    // 计算 Scale = (原始值 - 皮重) / 实际重量
    g_hx711_scale = (float)(current_raw - g_hx711_offset) / weight_g;

    rt_kprintf("Calibration complete.\n");
    rt_kprintf("New scale factor is: %d.%03d\n", (int)g_hx711_scale, (int)((g_hx711_scale - (int)g_hx711_scale) * 1000));
}

/**
 * @brief   获取实际重量
 */
float hx711_get_weight(void)
{
    long raw_data = hx711_get_value(HX711_SAMPLE_TIMES);
    if (g_hx711_scale == 0)
    {
        return 0.0f;
    }
    return (float)(raw_data - g_hx711_offset) / g_hx711_scale;
}

/*==================== 线程及MSH命令相关 ====================*/

/**
 * @brief 自动打印重量的线程入口函数
 * @param parameter - 线程参数（未使用）
 */
static void hx711_auto_print_entry(void *parameter)
{
    rt_kprintf("Auto print thread started. Interval: 0.333 seconds.\n");

    while (1)
    {
        float weight = hx711_get_weight();
        int weight_int, weight_dec;

        // 处理负数情况
        if (weight < 0)
        {
            weight = -weight;
            weight_int = (int)weight;
            weight_dec = (int)((weight - weight_int) * 1000); // 取3位小数
            rt_kprintf("[Thread] Current weight: -%d.%03d g\n", weight_int, weight_dec);
        }
        else
        {
            weight_int = (int)weight;
            weight_dec = (int)((weight - weight_int) * 1000); // 取3位小数
            rt_kprintf("[Thread] Current weight: %d.%03d g\n", weight_int, weight_dec);
        }

        rt_thread_mdelay(333); // 延时 0.333 秒
    }
}

/**
 * @brief MSH 命令：启动自动打印重量的线程
 */
static void hx711_auto_cmd(void)
{
    // 检查线程是否已经存在，防止重复创建
    if (hx711_auto_print_thread != RT_NULL)
    {
        rt_kprintf("Auto print thread is already running.\n");
        return;
    }

    // 创建线程
    hx711_auto_print_thread = rt_thread_create(
        "hx711_print",                  // 线程名称
        hx711_auto_print_entry,         // 线程入口函数
        RT_NULL,                        // 线程入口函数参数
        2048,                           // 线程栈大小
        25,                             // 线程优先级
        10);                            // 线程时间片

    // 检查线程是否创建成功
    if (hx711_auto_print_thread != RT_NULL)
    {
        // 启动线程
        rt_thread_startup(hx711_auto_print_thread);
    }
    else
    {
        rt_kprintf("Failed to create auto print thread.\n");
    }
}

/**
 * @brief MSH 命令：停止并删除自动打印重量的线程
 */
static void hx711_stop_cmd(void)
{
    // 检查线程句柄是否有效
    if (hx711_auto_print_thread == RT_NULL)
    {
        rt_kprintf("Auto print thread is not running.\n");
        return;
    }

    rt_kprintf("Stopping auto print thread...\n");
    // 删除线程
    rt_thread_delete(hx711_auto_print_thread);
    // 将线程句柄清空
    hx711_auto_print_thread = RT_NULL;
    rt_kprintf("Thread stopped.\n");
}


/**
 * @brief   打印当前重量的 MSH 命令
 */
static void hx711_get_cmd(void)
{
    float weight = hx711_get_weight();
    int weight_int, weight_dec;

    if (weight < 0)
    {
        weight = -weight;
        weight_int = (int)weight;
        weight_dec = (int)((weight - weight_int) * 1000);
        rt_kprintf("Current weight: -%d.%03d g\n", weight_int, weight_dec);
    }
    else
    {
        weight_int = (int)weight;
        weight_dec = (int)((weight - weight_int) * 1000);
        rt_kprintf("Current weight: %d.%03d g\n", weight_int, weight_dec);
    }
}

/**
 * @brief   校准 MSH 命令
 */
static void hx711_cal_cmd(int argc, char **argv)
{
    if (argc < 2)
    {
        rt_kprintf("Usage: hx711_cal [known_weight_g]\n");
        rt_kprintf("Example: Place a 100g weight on the scale and run 'hx711_cal 100'\n");
        return;
    }
    int weight = atoi(argv[1]);
    hx711_calibrate(weight);
}

/**
 * @brief  系统初始化时自动执行的函数
 */
int hx711_init(void)
{
    // 稍微延时，等待电源稳定
    rt_thread_delay(500);

    hx711_gpio_init();

    rt_kprintf("\n[HX711] Driver Initialized (Optimized by LCKFB-YZH)\n");
    rt_kprintf("---------------------------------------------------\n");
    rt_kprintf("  hx711_get         - Get current weight\n");
    rt_kprintf("  hx711_tare        - Tare the scale (Zeroing)\n");
    rt_kprintf("  hx711_cal [g]     - Calibrate with a known weight\n");
    rt_kprintf("  hx711_auto        - Start auto-printing weight\n");
    rt_kprintf("  hx711_stop        - Stop auto-printing\n");
    rt_kprintf("---------------------------------------------------\n");

    return RT_EOK;
}
// 自动初始化，如果需要手动调用请注释掉下面这行
// INIT_APP_EXPORT(hx711_init);

// 导出命令到 MSH/Finsh
MSH_CMD_EXPORT(hx711_init, init the hx711 driver);
MSH_CMD_EXPORT_ALIAS(hx711_get_cmd, hx711_get, Get current weight);
MSH_CMD_EXPORT(hx711_tare, Set current weight as zero);
MSH_CMD_EXPORT_ALIAS(hx711_cal_cmd, hx711_cal, Calibrate the sensor);
MSH_CMD_EXPORT_ALIAS(hx711_auto_cmd, hx711_auto, Start auto-printing weight thread);
MSH_CMD_EXPORT_ALIAS(hx711_stop_cmd, hx711_stop, Stop auto-printing thread);