#include "ina226.h"
#include <stdlib.h>
#include <string.h>

#define DBG_TAG "ina226"
#define DBG_LVL DBG_INFO
#include <rtdbg.h>

/* INA226 固定LSB（见数据手册） */
#define INA226_SHUNT_VOLT_LSB_V   (2.5e-6f)   /* 2.5 uV */
#define INA226_BUS_VOLT_LSB_V     (1.25e-3f)  /* 1.25 mV */

/* Mask/Enable寄存器功能选择与常用控制位
 * 说明：不同器件位定义可能略有差异，此处按INA226数据手册常见定义：
 *  - 功能选择（仅应选择一个）：
 *      SOL[15], SUL[14], BOL[13], BUL[12], POL[11], CNVR[10]
 *  - 其他常用控制位：
 *      LEN[4]（锁存使能），APOL[1]（ALERT极性，1=高有效）
 */
#define INA226_MASK_SOL      (1u << 15)
#define INA226_MASK_SUL      (1u << 14)
#define INA226_MASK_BOL      (1u << 13)
#define INA226_MASK_BUL      (1u << 12)
#define INA226_MASK_POL      (1u << 11)
#define INA226_MASK_CNVR     (1u << 10)

#define INA226_MASK_LEN      (1u << 4)
#define INA226_MASK_APOL     (1u << 1)

#define INA226_MASK_FUNC_BITS (INA226_MASK_SOL | INA226_MASK_SUL | INA226_MASK_BOL | INA226_MASK_BUL | INA226_MASK_POL | INA226_MASK_CNVR)

/* 工具：写16位寄存器（大端） */
static rt_err_t _ina226_write_reg16(ina226_t *dev, rt_uint8_t reg, rt_uint16_t value)
{
    RT_ASSERT(dev && dev->bus);
    rt_uint8_t buf[3];
    struct rt_i2c_msg msg;

    buf[0] = reg;
    buf[1] = (rt_uint8_t)(value >> 8);
    buf[2] = (rt_uint8_t)(value & 0xFF);

    msg.addr  = dev->addr_7bit;
    msg.flags = RT_I2C_WR;
    msg.len   = sizeof(buf);
    msg.buf   = buf;

    int ret = rt_i2c_transfer(dev->bus, &msg, 1);
    if (ret != 1)
    {
        return -RT_ERROR;
    }
    return RT_EOK;
}

/* 工具：读16位寄存器（大端） */
static rt_err_t _ina226_read_reg16(ina226_t *dev, rt_uint8_t reg, rt_uint16_t *out)
{
    RT_ASSERT(dev && dev->bus && out);
    struct rt_i2c_msg msgs[2];
    rt_uint8_t regbuf = reg;
    rt_uint8_t rbuf[2] = {0};

    msgs[0].addr  = dev->addr_7bit;
    msgs[0].flags = RT_I2C_WR;
    msgs[0].len   = 1;
    msgs[0].buf   = &regbuf;

    msgs[1].addr  = dev->addr_7bit;
    msgs[1].flags = RT_I2C_RD;
    msgs[1].len   = 2;
    msgs[1].buf   = rbuf;

    int ret = rt_i2c_transfer(dev->bus, msgs, 2);
    if (ret != 2)
    {
        return -RT_ERROR;
    }
    *out = ((rt_uint16_t)rbuf[0] << 8) | rbuf[1];
    return RT_EOK;
}

/* 配置CONFIG寄存器 */
static rt_err_t _ina226_write_config(ina226_t *dev,
                                     ina226_avg_t avg,
                                     ina226_ct_t vbus_ct,
                                     ina226_ct_t vshunt_ct,
                                     ina226_mode_t mode)
{
    /* CONFIG位定义：
       [15]RST [14:12]保留 [11:9]AVG [8:6]VBUSCT [5:3]VSHCT [2:0]MODE */
    rt_uint16_t cfg = 0;
    cfg |= ((rt_uint16_t)(avg & 0x7)     << 9);
    cfg |= ((rt_uint16_t)(vbus_ct & 0x7) << 6);
    cfg |= ((rt_uint16_t)(vshunt_ct & 0x7) << 3);
    cfg |= ((rt_uint16_t)(mode & 0x7)    << 0);
    return _ina226_write_reg16(dev, INA226_REG_CONFIG, cfg);
}

/* 计算并写入校准寄存器 */
static rt_err_t _ina226_calc_and_write_calib(ina226_t *dev, float r_shunt_ohms, float max_current_a)
{
    /* 推荐：Current_LSB = MaxExpectedCurrent / 32768
       Calibration = 0.00512 / (Current_LSB * Rshunt)
       Power_LSB = 25 * Current_LSB
     */
    if (r_shunt_ohms <= 0.0f || max_current_a <= 0.0f)
    {
        return -RT_ERROR;
    }

    float current_lsb = max_current_a / 32768.0f;

    /* 避免过小LSB导致校准溢出 */
    if (current_lsb < 1e-6f) current_lsb = 1e-6f;

    float cal_f = 0.00512f / (current_lsb * r_shunt_ohms);
    /* 四舍五入到最近整数 */
    rt_uint32_t cal = (rt_uint32_t)(cal_f + 0.5f);
    if (cal == 0 || cal > 0xFFFF)
    {
        /* 如果溢出，尝试增大current_lsb（降低灵敏度） */
        current_lsb = 0.00512f / (0xFFFE * r_shunt_ohms);
        cal = (rt_uint32_t)(0.00512f / (current_lsb * r_shunt_ohms) + 0.5f);
        if (cal == 0 || cal > 0xFFFF)
        {
            LOG_E("INA226 calibration failed, cal=%u", cal);
            return -RT_ERROR;
        }
    }

    rt_err_t res = _ina226_write_reg16(dev, INA226_REG_CALIB, (rt_uint16_t)cal);
    if (res != RT_EOK) return res;

    dev->r_shunt_ohms = r_shunt_ohms;
    dev->current_lsb_a = current_lsb;
    dev->power_lsb_w   = 25.0f * current_lsb;
    return RT_EOK;
}

ina226_t *ina226_init(const char *i2c_bus_name,
                      rt_uint8_t addr_7bit,
                      float r_shunt_ohms,
                      float max_current_a,
                      ina226_avg_t avg,
                      ina226_ct_t vbus_ct,
                      ina226_ct_t vshunt_ct,
                      ina226_mode_t mode)
{
    if (!i2c_bus_name) return RT_NULL;

    ina226_t *dev = (ina226_t *)rt_calloc(1, sizeof(ina226_t));
    if (!dev)
    {
        LOG_E("calloc ina226_t failed");
        return RT_NULL;
    }

    dev->bus = (struct rt_i2c_bus_device *)rt_device_find(i2c_bus_name);
    if (!dev->bus)
    {
        LOG_E("I2C bus %s not found", i2c_bus_name);
        rt_free(dev);
        return RT_NULL;
    }
    dev->addr_7bit = addr_7bit & 0x7F;

    dev->lock = rt_mutex_create("ina226", RT_IPC_FLAG_PRIO);
    if (!dev->lock)
    {
        rt_free(dev);
        return RT_NULL;
    }

    /* 配置：平均16次，转换时间1.1ms，连续模式为常用默认 */
    if (_ina226_write_config(dev, avg, vbus_ct, vshunt_ct, mode) != RT_EOK)
    {
        LOG_E("write config failed");
        ina226_deinit(dev);
        return RT_NULL;
    }

    if (_ina226_calc_and_write_calib(dev, r_shunt_ohms, max_current_a) != RT_EOK)
    {
        LOG_E("write calib failed");
        ina226_deinit(dev);
        return RT_NULL;
    }

    LOG_I("INA226 init ok: addr=0x%02X, Rshunt=%.6f ohm, I_LSB=%.9f A/lsb",
          dev->addr_7bit, dev->r_shunt_ohms, dev->current_lsb_a);
    return dev;
}

rt_err_t ina226_set_calibration(ina226_t *dev, float r_shunt_ohms, float max_current_a)
{
    if (!dev) return -RT_ERROR;
    rt_mutex_take(dev->lock, RT_WAITING_FOREVER);
    rt_err_t res = _ina226_calc_and_write_calib(dev, r_shunt_ohms, max_current_a);
    rt_mutex_release(dev->lock);
    return res;
}

rt_err_t ina226_read_bus_voltage(ina226_t *dev, float *volts)
{
    if (!dev || !volts) return -RT_ERROR;
    rt_uint16_t raw;
    rt_mutex_take(dev->lock, RT_WAITING_FOREVER);
    rt_err_t res = _ina226_read_reg16(dev, INA226_REG_BUS_VOLT, &raw);
    rt_mutex_release(dev->lock);
    if (res != RT_EOK) return res;

    /* 无符号，LSB=1.25mV */
    *volts = (float)raw * INA226_BUS_VOLT_LSB_V;
    return RT_EOK;
}

rt_err_t ina226_read_shunt_voltage(ina226_t *dev, float *volts)
{
    if (!dev || !volts) return -RT_ERROR;
    rt_uint16_t raw;
    rt_mutex_take(dev->lock, RT_WAITING_FOREVER);
    rt_err_t res = _ina226_read_reg16(dev, INA226_REG_SHUNT_VOLT, &raw);
    rt_mutex_release(dev->lock);
    if (res != RT_EOK) return res;

    /* 有符号，LSB=2.5uV */
    int16_t sraw = (int16_t)raw;
    *volts = (float)sraw * INA226_SHUNT_VOLT_LSB_V;
    return RT_EOK;
}

rt_err_t ina226_read_current(ina226_t *dev, float *amps)
{
    if (!dev || !amps) return -RT_ERROR;
    rt_uint16_t raw;
    rt_mutex_take(dev->lock, RT_WAITING_FOREVER);
    rt_err_t res = _ina226_read_reg16(dev, INA226_REG_CURRENT, &raw);
    rt_mutex_release(dev->lock);
    if (res != RT_EOK) return res;

    int16_t sraw = (int16_t)raw;
    *amps = (float)sraw * dev->current_lsb_a;
    return RT_EOK;
}

rt_err_t ina226_read_power(ina226_t *dev, float *watts)
{
    if (!dev || !watts) return -RT_ERROR;
    rt_uint16_t raw;
    rt_mutex_take(dev->lock, RT_WAITING_FOREVER);
    rt_err_t res = _ina226_read_reg16(dev, INA226_REG_POWER, &raw);
    rt_mutex_release(dev->lock);
    if (res != RT_EOK) return res;

    /* 无符号，Power_LSB = 25 * Current_LSB */
    *watts = (float)raw * dev->power_lsb_w;
    return RT_EOK;
}

/* ============== Alert 配置 ============== */
static rt_err_t _ina226_write_mask_enable(ina226_t *dev, rt_uint16_t value)
{
    return _ina226_write_reg16(dev, INA226_REG_MASK_ENABLE, value);
}

static rt_err_t _ina226_read_mask_enable(ina226_t *dev, rt_uint16_t *value)
{
    return _ina226_read_reg16(dev, INA226_REG_MASK_ENABLE, value);
}

rt_err_t ina226_config_alert(ina226_t *dev,
                             ina226_alert_t type,
                             float limit_value,
                             rt_bool_t latch,
                             rt_bool_t active_high)
{
    if (!dev) return -RT_ERROR;

    /* 根据类型转换AlertLimit寄存器值 */
    rt_uint16_t limit_reg = 0;
    switch (type)
    {
    case INA226_ALERT_SOL: /* Shunt Over: 有符号 */
    case INA226_ALERT_SUL: /* Shunt Under: 有符号 */
    {
        float lsb = INA226_SHUNT_VOLT_LSB_V;
        float val = limit_value / lsb;  /* 可为负 */
        if (val > 32767.0f) val = 32767.0f;
        if (val < -32768.0f) val = -32768.0f;
        int16_t s = (int16_t)(val > 0 ? (val + 0.5f) : (val - 0.5f)); /* 四舍五入 */
        limit_reg = (rt_uint16_t)s;
        break;
    }
    case INA226_ALERT_BOL: /* Bus Over: 无符号 */
    case INA226_ALERT_BUL: /* Bus Under: 无符号 */
    {
        if (limit_value < 0.0f) limit_value = 0.0f;
        float val = limit_value / INA226_BUS_VOLT_LSB_V;
        if (val > 65535.0f) val = 65535.0f;
        limit_reg = (rt_uint16_t)(val + 0.5f);
        break;
    }
    case INA226_ALERT_POL: /* Power Over: 无符号 */
    {
        if (dev->power_lsb_w <= 0.0f)
        {
            LOG_E("power LSB invalid, calibrate first");
            return -RT_ERROR;
        }
        if (limit_value < 0.0f) limit_value = 0.0f;
        float val = limit_value / dev->power_lsb_w;
        if (val > 65535.0f) val = 65535.0f;
        limit_reg = (rt_uint16_t)(val + 0.5f);
        break;
    }
    default:
        return -RT_ERROR;
    }

    /* 组装Mask/Enable功能选择和控制位 */
    rt_uint16_t func_bit = 0;
    switch (type)
    {
    case INA226_ALERT_SOL: func_bit = INA226_MASK_SOL; break;
    case INA226_ALERT_SUL: func_bit = INA226_MASK_SUL; break;
    case INA226_ALERT_BOL: func_bit = INA226_MASK_BOL; break;
    case INA226_ALERT_BUL: func_bit = INA226_MASK_BUL; break;
    case INA226_ALERT_POL: func_bit = INA226_MASK_POL; break;
    default: break;
    }

    rt_uint16_t mask = 0;
    if (latch) mask |= INA226_MASK_LEN;
    if (active_high) mask |= INA226_MASK_APOL;
    mask |= func_bit;

    /* 写入顺序：先写AlertLimit，再写Mask/Enable 以避免短暂的误触发 */
    rt_err_t res;
    rt_mutex_take(dev->lock, RT_WAITING_FOREVER);
    res = _ina226_write_reg16(dev, INA226_REG_ALERT_LIMIT, limit_reg);
    if (res == RT_EOK)
    {
        /* 清除其它功能选择位，保留LEN/APOL设置 */
        /* 读回当前Mask，清除功能选择位，再设置本次功能选择与控制位 */
        rt_uint16_t old_mask = 0;
        if (_ina226_read_mask_enable(dev, &old_mask) == RT_EOK)
        {
            old_mask &= ~INA226_MASK_FUNC_BITS; /* 清功能位 */
            /* 先保留之前的LEN/APOL设定，然后覆盖为当前传入的设定 */
            old_mask &= ~(INA226_MASK_LEN | INA226_MASK_APOL);
            mask |= (old_mask & ~(rt_uint16_t)0); /* 将之前的非功能位（除LEN/APOL外）保留 */
        }
        res = _ina226_write_mask_enable(dev, (old_mask & ~INA226_MASK_FUNC_BITS) | mask);
    }
    rt_mutex_release(dev->lock);

    if (res == RT_EOK)
    {
        LOG_I("INA226 alert configured: type=%d, limit_reg=0x%04X, latch=%d, apol=%d",
              (int)type, limit_reg, latch ? 1 : 0, active_high ? 1 : 0);
    }
    return res;
}

rt_err_t ina226_disable_alert(ina226_t *dev)
{
    if (!dev) return -RT_ERROR;

    rt_err_t res;
    rt_mutex_take(dev->lock, RT_WAITING_FOREVER);
    rt_uint16_t mask = 0;
    res = _ina226_read_mask_enable(dev, &mask);
    if (res == RT_EOK)
    {
        mask &= ~INA226_MASK_FUNC_BITS; /* 清除功能选择位，保留其他控制位 */
        res = _ina226_write_mask_enable(dev, mask);
    }
    rt_mutex_release(dev->lock);

    if (res == RT_EOK) LOG_I("INA226 alert disabled");
    return res;
}

void ina226_deinit(ina226_t *dev)
{
    if (!dev) return;
    if (dev->lock) rt_mutex_delete(dev->lock);
    rt_free(dev);
}

/* ============ 简单的MSH命令，方便调试 ============ */
#ifdef RT_USING_FINSH
#include <finsh.h>

static ina226_t *g_ina226 = RT_NULL;

/* 例：ina226_probe i2c1 0x40 0.015 3.0
   使用i2c1，地址0x40，采样电阻15mΩ，最大电流3A，AVG=16，CT=1.1ms，连续模式 */
static int ina226_probe_cmd(int argc, char **argv)
{
    if (argc < 5)
    {
        rt_kprintf("Usage: %s <i2c_bus> <addr_hex> <r_shunt_ohms> <max_current_a>\n", argv[0]);
        rt_kprintf("Example: %s i2c1 0x40 0.015 3.0\n", argv[0]);
        return -1;
    }
    const char *bus = argv[1];
    rt_uint8_t addr = (rt_uint8_t)strtoul(argv[2], RT_NULL, 0);
    float rsh = (float)atof(argv[3]);
    float imax = (float)atof(argv[4]);

    if (g_ina226)
    {
        ina226_deinit(g_ina226);
        g_ina226 = RT_NULL;
    }

    g_ina226 = ina226_init(bus, addr, rsh, imax,
                           INA226_AVG_16, INA226_CT_1100US, INA226_CT_1100US, INA226_MODE_SHUNT_BUS_CONT);
    if (!g_ina226)
    {
        rt_kprintf("INA226 probe failed.\n");
        return -1;
    }
    rt_kprintf("INA226 probe ok.\n");
    return 0;
}
MSH_CMD_EXPORT_ALIAS(ina226_probe_cmd, ina226_probe, probe ina226 device);

/* 读一次所有数据 */
static int ina226_read_once_cmd(int argc, char **argv)
{
    (void)argc; (void)argv;
    if (!g_ina226)
    {
        rt_kprintf("Please probe first: ina226_probe i2c1 0x40 0.015 3.0\n");
        return -1;
    }
    float vb=0, vs=0, ia=0, pw=0;
    if (ina226_read_bus_voltage(g_ina226, &vb) == RT_EOK &&
        ina226_read_shunt_voltage(g_ina226, &vs) == RT_EOK &&
        ina226_read_current(g_ina226, &ia) == RT_EOK &&
        ina226_read_power(g_ina226, &pw) == RT_EOK)
    {
        rt_kprintf("Bus=%.3f V, Shunt=%.6f V, I=%.6f A, P=%.6f W\n", vb, vs, ia, pw);
        return 0;
    }
    rt_kprintf("Read failed.\n");
    return -1;
}
MSH_CMD_EXPORT_ALIAS(ina226_read_once_cmd, ina226_read, read once from ina226);

/* 连续打印，例：ina226_log 1000 (ms) */
static rt_thread_t g_log_th = RT_NULL;
static volatile int g_log_run = 0;

static void _ina226_log_entry(void *parameter)
{
    int period_ms = (int)(uintptr_t)parameter;
    while (g_log_run)
    {
        float vb=0, vs=0, ia=0, pw=0;
        if (ina226_read_bus_voltage(g_ina226, &vb) == RT_EOK &&
            ina226_read_shunt_voltage(g_ina226, &vs) == RT_EOK &&
            ina226_read_current(g_ina226, &ia) == RT_EOK &&
            ina226_read_power(g_ina226, &pw) == RT_EOK)
        {
            rt_kprintf("[INA226] V=%.3fV I=%.6fA P=%.6fW (Vsh=%.6fV)\n", vb, ia, pw, vs);
        }
        else
        {
            rt_kprintf("[INA226] read error\n");
        }
        rt_thread_mdelay(period_ms);
    }
}

static int ina226_log_cmd(int argc, char **argv)
{
    if (!g_ina226)
    {
        rt_kprintf("Please probe first: ina226_probe i2c1 0x40 0.015 3.0\n");
        return -1;
    }
    if (argc < 2)
    {
        rt_kprintf("Usage: %s <period_ms | stop>\n", argv[0]);
        return -1;
    }
    if (!strcmp(argv[1], "stop"))
    {
        g_log_run = 0;
        if (g_log_th)
        {
            rt_thread_delete(g_log_th);
            g_log_th = RT_NULL;
        }
        rt_kprintf("ina226 log stopped.\n");
        return 0;
    }
    int period = atoi(argv[1]);
    if (period < 10) period = 10;

    if (g_log_th)
    {
        rt_kprintf("log already running, stop first.\n");
        return -1;
    }
    g_log_run = 1;
    g_log_th = rt_thread_create("ina226log", _ina226_log_entry, (void*)(uintptr_t)period, 2048, RT_THREAD_PRIORITY_MAX - 2, 10);
    if (!g_log_th)
    {
        g_log_run = 0;
        rt_kprintf("create log thread failed.\n");
        return -1;
    }
    rt_thread_startup(g_log_th);
    rt_kprintf("ina226 log started, period=%dms\n", period);
    return 0;
}
MSH_CMD_EXPORT_ALIAS(ina226_log_cmd, ina226_log, continuous log from ina226);

/* ============ Alert调试命令 ============
 * 例：
 *   ina226_alert sol 0.05 1 high   // Shunt Over-Limit 阈值50mV，锁存，高电平有效
 *   ina226_alert bol 12.0 0 low    // Bus Over-Limit 阈值12V，非锁存，低电平有效
 *   ina226_alert pol 10.0 1 high   // Power Over-Limit 阈值10W
 *   ina226_alert off               // 关闭Alert功能
 */
static int ina226_alert_cmd(int argc, char **argv)
{
    if (!g_ina226)
    {
        rt_kprintf("Please probe first: ina226_probe i2c1 0x40 0.015 3.0\n");
        return -1;
    }
    if (argc < 2)
    {
        rt_kprintf("Usage: %s <sol|sul|bol|bul|pol|off> [limit] [latch=0|1] [pol=low|high]\n", argv[0]);
        return -1;
    }
    if (!strcmp(argv[1], "off"))
    {
        if (ina226_disable_alert(g_ina226) == RT_EOK)
            rt_kprintf("alert disabled.\n");
        else
            rt_kprintf("alert disable failed.\n");
        return 0;
    }

    if (argc < 3)
    {
        rt_kprintf("missing limit value.\n");
        return -1;
    }

    ina226_alert_t type;
    if      (!strcmp(argv[1], "sol")) type = INA226_ALERT_SOL;
    else if (!strcmp(argv[1], "sul")) type = INA226_ALERT_SUL;
    else if (!strcmp(argv[1], "bol")) type = INA226_ALERT_BOL;
    else if (!strcmp(argv[1], "bul")) type = INA226_ALERT_BUL;
    else if (!strcmp(argv[1], "pol")) type = INA226_ALERT_POL;
    else
    {
        rt_kprintf("unknown type: %s\n", argv[1]);
        return -1;
    }

    float limit = (float)atof(argv[2]);
    rt_bool_t latch = RT_FALSE;
    rt_bool_t apol_high = RT_FALSE;

    if (argc >= 4) latch = (atoi(argv[3]) != 0) ? RT_TRUE : RT_FALSE;
    if (argc >= 5) apol_high = (!strcmp(argv[4], "high")) ? RT_TRUE : RT_FALSE;

    if (ina226_config_alert(g_ina226, type, limit, latch, apol_high) == RT_EOK)
        rt_kprintf("alert configured.\n");
    else
        rt_kprintf("alert configure failed.\n");
    return 0;
}
MSH_CMD_EXPORT_ALIAS(ina226_alert_cmd, ina226_alert, configure ina226 alert);

#endif /* RT_USING_FINSH */