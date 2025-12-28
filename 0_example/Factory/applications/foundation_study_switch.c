/*
 * Copyright (c) 2025, LCKFB-YZH
 * Foundation Study Board Resource Switch Implementation
 */

#include "foundation_study_switch.h"
#include "x9555.h"

#define LOG_TAG "fs.sw"
#define LOG_LVL LOG_LVL_DBG
#include <ulog.h>

/* 定义初始化回调函数指针类型 */
typedef void (*fs_func_init_t)(void);

/* 内部配置结构体 - 升级版 */
typedef struct
{
    const char *desc;           // 功能描述
    uint8_t pin;                // 对应的引脚 (X9555_IO_0_x)
    uint8_t logic_level;        // 目标电平 (0 或 1)
    fs_func_init_t init_ops;    // [新增] 切换后的软件初始化回调
} fs_rsrc_cfg_t;

/*
 * 外部驱动初始化函数声明 (示例)
 * 在实际工程中，建议包含对应的头文件，这里为了编译通过使用 weak 或 extern
 */
// extern void audio_amp_init(void);
// extern void hx711_init(void);
// extern void adc_pin_init(void);
// ...

extern void I2S2_Init(void);

/*
 * 映射表: 索引必须与 fs_switch_item_t 枚举严格对应
 *
 * 工程实践建议：
 * 对于不需要额外初始化的简单的GPIO控制，填 RT_NULL。
 * 对于复杂的总线设备（I2S, SPI, ADC），填入对应的 init 函数名。
 */
static const fs_rsrc_cfg_t rsrc_table[] =
{
    /* BIT 1: Audio Control */
    {"[BIT1-OFF] Audio Mute (Safe)",      X9555_IO_0_0, 0, RT_NULL},          // 关静音通常不需要复杂初始化
    {"[BIT1-ON ] Audio Amp Enable",       X9555_IO_0_0, 1, RT_NULL},          // 建议填入 audio_dev_init

    /* BIT 2: ADC / Weight */
    {"[BIT2-OFF] HX711 (Weight)",         X9555_IO_0_1, 0, RT_NULL},          // 建议填入 hx711_sensor_init
    {"[BIT2-ON ] ADC Pin Header",         X9555_IO_0_1, 1, RT_NULL},          // 建议填入 adc_channel_init

    /* BIT 3: Bus Interface */
    {"[BIT3-OFF] SPI Flash/IMU",          X9555_IO_0_2, 0, RT_NULL},          // 建议填入 spi_flash_init
    {"[BIT3-ON ] I2S Audio",              X9555_IO_0_2, 1, I2S2_Init},          // 建议填入 i2s_sound_init

    /* BIT 4: Buzzer */
    {"[BIT4-OFF] Active Buzzer",          X9555_IO_0_3, 0, RT_NULL},          // 简单的 GPIO 操作
    {"[BIT4-ON ] Passive Buzzer",         X9555_IO_0_3, 1, RT_NULL},          // 建议填入 pwm_buzzer_init

    /* BIT 5: Motor / Servo */
    {"[BIT5-OFF] Servo Interface",        X9555_IO_0_4, 0, RT_NULL},          // 建议填入 servo_pwm_init
    {"[BIT5-ON ] DC Motor 2",             X9555_IO_0_4, 1, RT_NULL},          // 建议填入 motor_driver_init

    /* BIT 6: Input Device */
    {"[BIT6-OFF] EC11 Knob",              X9555_IO_0_5, 0, RT_NULL},          // 建议填入 ec11_pulse_init
    {"[BIT6-ON ] Motor Encoder 2",        X9555_IO_0_5, 1, RT_NULL},          // 建议填入 pulse_encoder_init

    /* BIT 7: Lighting */
    {"[BIT7-OFF] Onboard RGB",            X9555_IO_0_6, 0, RT_NULL},          // 建议填入 onboard_led_init
    {"[BIT7-ON ] Ext RGB Strip",          X9555_IO_0_6, 1, RT_NULL},          // 建议填入 ws2812_spi_init

    /* BIT 8: Stepper */
    {"[BIT8-OFF] Onboard Stepper",        X9555_IO_0_7, 0, RT_NULL},          // 建议填入 uln2003_gpio_init
    {"[BIT8-ON ] Ext Stepper Driver",     X9555_IO_0_7, 1, RT_NULL},          // 建议填入 step_dir_driver_init
};

static x9555_device_t fs_sw_dev = RT_NULL;

int foundation_study_resource_init(void)
{
    if (fs_sw_dev != RT_NULL) return 0;

    /*
     * interrupt_pin_name: 必须传 "RT_NULL" 字符串，告诉驱动我们不用中断引脚
     * i2c_bus_name: "i2c1"
     * address: 0x20
     */
    fs_sw_dev = x9555_init("RT_NULL", "i2c1", 0x20);

    if (fs_sw_dev == RT_NULL)
    {
        LOG_E("Init Failed! Cannot find PCA9555 on i2c1 or init error.");
        return -1;
    }

    /* 默认设为输入 (高阻)，由物理拨码控制 */
    x9555_port_mode(fs_sw_dev, X9555_PORT_0, X9555_INPUT);

    // LOG_D("FS Switch Initialized Success."); // 减少刷屏
    return 0;
}

int foundation_study_resource_switch(fs_switch_item_t item)
{
    rt_bool_t check_level;
    rt_uint8_t read_val;

    if (item >= FS_ITEM_MAX)
    {
        LOG_E("Invalid item index: %d", item);
        return -1;
    }

    /* 自动初始化 */
    if (fs_sw_dev == RT_NULL)
    {
        if (foundation_study_resource_init() != 0) return -1;
    }

    const fs_rsrc_cfg_t *cfg = &rsrc_table[item];

    /*
     * 步骤 1: 释放总线 (Set to Input) 并读取物理状态
     * 目的：检测物理拨码开关到底在哪一边
     */
    x9555_pin_mode(fs_sw_dev, cfg->pin, X9555_INPUT);

    /*
     * 延时一小会儿让电平由电阻分压决定 (如果之前被强拉了)
     * PCA9555切换模式很快，但外部电容放电需要时间，这里给2ms足矣
     */
    rt_thread_mdelay(2);

    /* 读取 Input Register */
    check_level = x9555_pin_read(fs_sw_dev, cfg->pin, X9555_INPUT);
    read_val = (check_level == X9555_PIN_HIGH) ? 1 : 0;

    if (read_val != cfg->logic_level)
    {
        /*
         * 只有当物理状态和目标状态不一致时，才打印 Warning
         * 这样在正常使用（拨码正确）时，控制台很干净
         */
        LOG_W("Conflict detected on %s!", cfg->desc);
        LOG_W("Physical switch is opposite. Overriding by software...");
    }
    else
    {
        /* 物理位置正确，顺手打印个 Info */
        LOG_I("Select: %s (Physical match)", cfg->desc);
    }

    /*
     * 步骤 2: 强力接管 (Set to Output & Write Level)
     * 只有硬件通路打通了，后面的软件初始化才有意义
     */
    x9555_pin_mode(fs_sw_dev, cfg->pin, X9555_OUTPUT);

    if (cfg->logic_level == 1)
        x9555_pin_write(fs_sw_dev, cfg->pin, X9555_PIN_HIGH);
    else
        x9555_pin_write(fs_sw_dev, cfg->pin, X9555_PIN_LOW);

    /*
     * 关键步骤: 给硬件一点稳定时间
     * 模拟开关、继电器或 MOS 管导通需要微秒到毫秒级的时间。
     * 如果立刻初始化外设（比如 I2C），可能会因为电气连接还没稳而失败。
     */
    rt_thread_mdelay(10);

    /*
     * 步骤 3: 执行软件初始化回调 (Software Driver Init)
     * 检查表中是否配置了 init_ops，如果有，则执行。
     */
    if (cfg->init_ops != RT_NULL)
    {
        LOG_D("Hardware ready. Executing software init callback...");
        cfg->init_ops();
    }

    return 0;
}

/* ================= MSH 测试命令 ================= */
static void fs_switch(int argc, char** argv)
{
    if (argc < 2)
    {
        rt_kprintf("\nUsage: fs_switch <ID>\n");
        rt_kprintf("================ Resource Conflict List ================\n");
        rt_kprintf("| ID  | Function (Conflict Pair)                       | Init Ops |\n");
        rt_kprintf("|-----|------------------------------------------------|----------|\n");

        /* 修复点 2: 完整列举所有冲突项，两两一组显示 */
        for (int i = 0; i < FS_ITEM_MAX; i += 2)
        {
            /* 打印偶数项 (OFF) */
            rt_kprintf("| %-3d | %-46s | %-8s |\n",
                        i,
                        rsrc_table[i].desc,
                        (rsrc_table[i].init_ops) ? "YES" : "NO");
            /* 打印奇数项 (ON) */
            rt_kprintf("| %-3d | %-46s | %-8s |\n",
                        i + 1,
                        rsrc_table[i+1].desc,
                        (rsrc_table[i+1].init_ops) ? "YES" : "NO");

            if (i < FS_ITEM_MAX - 2)
                rt_kprintf("|-----|------------------------------------------------|----------|\n");
        }
        rt_kprintf("===================================================================\n");
        return;
    }

    int item = atoi(argv[1]);
    foundation_study_resource_switch((fs_switch_item_t)item);
}
MSH_CMD_EXPORT(fs_switch, Switch Foundation Study Board Resource);