/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * ES8388 codec driver with I2C retry
 * - Add multi-attempt I2C read/write with small delay
 * - Protect R-M-W sequences when read fails
 * - Optional mutex to avoid I2C bus contention
 *
 * Date           Author       Notes
 * 2019-07-31     Zero-Free    first implementation
 * 2025-09-11     Copilot      Add I2C retry + robustness
 */

#include <rtthread.h>
#include <rtdevice.h>
#include "drv_es8388.h"

#include "rtdbg.h"

/* ES8388 I2C address: 0x10 if CE=0 */
#define ES8388_ADDR 0x10

/* I2C retry policy */
#ifndef ES8388_I2C_MAX_RETRY
#define ES8388_I2C_MAX_RETRY     2
#endif
#ifndef ES8388_I2C_RETRY_DELAY_MS
#define ES8388_I2C_RETRY_DELAY_MS 1
#endif

/* Optional: verify critical writes by read-back in init phase */
#ifndef ES8388_VERIFY_WRITES
#define ES8388_VERIFY_WRITES     0
#endif

struct es8388_device
{
    struct rt_i2c_bus_device *i2c;
    rt_uint16_t pin;          /* PA of external amplifier; if none, keep RT_NULL */
    rt_mutex_t  lock;         /* optional bus lock */
};

static struct es8388_device es_dev = {0};

/* ---- I2C helpers with retry and optional mutex ---- */

static inline void es_lock(void)
{
    if (es_dev.lock) rt_mutex_take(es_dev.lock, RT_WAITING_FOREVER);
}
static inline void es_unlock(void)
{
    if (es_dev.lock) rt_mutex_release(es_dev.lock);
}

static int i2c_transfer_retry(struct rt_i2c_bus_device *bus, struct rt_i2c_msg *msgs, int num)
{
    for (int attempt = 1; attempt <= ES8388_I2C_MAX_RETRY; attempt++)
    {
        int ret = rt_i2c_transfer(bus, msgs, num);
        if (ret == num) return ret;
        rt_thread_mdelay(ES8388_I2C_RETRY_DELAY_MS);
    }
    return 0; /* fail */
}

static rt_uint8_t reg_read(rt_uint8_t addr)
{
    struct rt_i2c_msg msg[2];
    rt_uint8_t val = 0xFF;

    RT_ASSERT(es_dev.i2c != RT_NULL);

    msg[0].addr  = ES8388_ADDR;
    msg[0].flags = RT_I2C_WR;
    msg[0].len   = 1;
    msg[0].buf   = &addr;

    msg[1].addr  = ES8388_ADDR;
    msg[1].flags = RT_I2C_RD;
    msg[1].len   = 1;
    msg[1].buf   = &val;

    es_lock();
    int ok = i2c_transfer_retry(es_dev.i2c, msg, 2);
    es_unlock();

    if (!ok)
    {
        LOG_E("ES8388 I2C read fail after %d retries, reg=0x%02X", ES8388_I2C_MAX_RETRY, addr);
        return 0xFF;
    }
    return val;
}

static void reg_write(rt_uint8_t addr, rt_uint8_t val)
{
    struct rt_i2c_msg msgs[1];
    rt_uint8_t buff[2] = {addr, val};

    RT_ASSERT(es_dev.i2c != RT_NULL);

    msgs[0].addr  = ES8388_ADDR;
    msgs[0].flags = RT_I2C_WR;
    msgs[0].len   = 2;
    msgs[0].buf   = buff;

    es_lock();
    int ok = i2c_transfer_retry(es_dev.i2c, msgs, 1);
    es_unlock();

    if (!ok)
    {
        LOG_E("ES8388 I2C write fail after %d retries, reg=0x%02X, val=0x%02X",
                   ES8388_I2C_MAX_RETRY, addr, val);
    }
}

#if ES8388_VERIFY_WRITES
static rt_bool_t reg_write_verify(rt_uint8_t addr, rt_uint8_t val)
{
    for (int attempt = 1; attempt <= ES8388_I2C_MAX_RETRY; attempt++)
    {
        reg_write(addr, val);
        rt_uint8_t rd = reg_read(addr);
        if (rd == val) return RT_TRUE;
        rt_thread_mdelay(ES8388_I2C_RETRY_DELAY_MS);
    }
    rt_kprintf("ES8388 I2C write-verify failed, reg=0x%02X want=0x%02X got=0x%02X\n",
               addr, val, reg_read(addr));
    return RT_FALSE;
}
#define REG_WRITE(addr, val) reg_write_verify((addr), (val))
#else
#define REG_WRITE(addr, val) reg_write((addr), (val))
#endif

static int es8388_set_adc_dac_volume(int mode, int volume, int dot)
{
    if (volume < -96) volume = -96;
    if (volume > 0)   volume = 0;
    dot = (dot >= 5 ? 1 : 0);
    int code = (-volume << 1) + dot;

    if (mode == ES_MODE_ADC || mode == ES_MODE_DAC_ADC)
    {
        REG_WRITE(ES8388_ADCCONTROL8, code);
        REG_WRITE(ES8388_ADCCONTROL9, code);
    }
    if (mode == ES_MODE_DAC || mode == ES_MODE_DAC_ADC)
    {
        REG_WRITE(ES8388_DACCONTROL5, code);
        REG_WRITE(ES8388_DACCONTROL4, code);
    }
    return 0;
}

void es8388_set_voice_mute(rt_bool_t enable)
{
    rt_uint8_t v = reg_read(ES8388_DACCONTROL3);
    if (v == 0xFF) return; /* read failed, skip to avoid corrupt write */
    v = (v & ~0x04) | ((enable ? 1 : 0) << 2);
    REG_WRITE(ES8388_DACCONTROL3, v);
}

void es8388_pa_power(rt_bool_t enable)
{
    if (es_dev.pin == (rt_uint16_t)RT_NULL) return;
    rt_pin_mode(es_dev.pin, PIN_MODE_OUTPUT);
    rt_pin_write(es_dev.pin, enable ? PIN_HIGH : PIN_LOW);
}

rt_err_t es8388_init(const char *i2c_name, rt_uint16_t pin)
{
    /* find bus */
    es_dev.i2c = rt_i2c_bus_device_find(i2c_name);
    if (!es_dev.i2c)
    {
        rt_kprintf("ES8388: i2c bus '%s' not found\n", i2c_name);
        return -RT_ERROR;
    }
    es_dev.pin = pin;

    /* create optional mutex */
    if (!es_dev.lock)
    {
        es_dev.lock = rt_mutex_create("es83", RT_IPC_FLAG_PRIO);
        if (!es_dev.lock)
        {
            rt_kprintf("ES8388: warn, mutex create failed, continue without lock\n");
        }
    }

    rt_thread_mdelay(50);

    /* Reset */
    REG_WRITE(0x00, 0x80);
    rt_thread_mdelay(50);
    REG_WRITE(0x00, 0x00);
    rt_thread_mdelay(50);

    /* Mute first */
    REG_WRITE(ES8388_DACCONTROL3, 0x04);

    /* I2S slave, power-up digital, keep ADC/DAC powered down initially */
    REG_WRITE(ES8388_CONTROL2,   0x50);
    REG_WRITE(ES8388_CHIPPOWER,  0x00); /* power up core */
    REG_WRITE(ES8388_MASTERMODE, 0x00); /* I2S slave */

    /* DAC path (playback) basic config */
    REG_WRITE(ES8388_DACPOWER,    0xC0); /* power down analog outs during init */
    REG_WRITE(ES8388_CONTROL1,    0x12); /* Play&Record Mode */
    REG_WRITE(ES8388_DACCONTROL1, 0x18); /* DAC: I2S, 16bit */
    REG_WRITE(ES8388_DACCONTROL2, 0x02); /* single speed, ratio=256fs */
    REG_WRITE(ES8388_DACCONTROL16,0x00);
    REG_WRITE(ES8388_DACCONTROL17,0x9C);
    REG_WRITE(ES8388_DACCONTROL20,0x9C);
    REG_WRITE(ES8388_DACCONTROL21,0x80); /* use same LRCK, enable DAC path when needed */
    REG_WRITE(ES8388_DACCONTROL23,0x00);
    es8388_set_adc_dac_volume(ES_MODE_DAC, 0, 0);
    /* Keep DAC powered off until start */
    REG_WRITE(ES8388_DACPOWER,    0x00);

    /* ADC path (record) config, keep powered down until I2S clock stable */
    REG_WRITE(ES8388_ADCPOWER,     0xFF); /* power down ADC blocks */
    REG_WRITE(ES8388_ADCCONTROL1,  0x88); /* moderate PGA */
    //板载麦克风单端输入
    //REG_WRITE(ES8388_ADCCONTROL2,  0x00);
    //板载麦克风差分输入
    REG_WRITE(ES8388_ADCCONTROL2,  0xF0);
    //外接3.5mm耳机单端
    //REG_WRITE(ES8388_ADCCONTROL2,  0x04);


    REG_WRITE(ES8388_ADCCONTROL3,  0x00); /* MIC boost off initially */
    REG_WRITE(ES8388_ADCCONTROL4,  0x0C); /* I2S Philips, 16bit */
    REG_WRITE(ES8388_ADCCONTROL5,  0x02); /* 256fs */
    REG_WRITE(ES8388_ADCCONTROL8,  0x00); /* ADC L vol 0dB */
    REG_WRITE(ES8388_ADCCONTROL9,  0x00); /* ADC R vol 0dB */

    /* PA (if any) */
    es8388_pa_power(RT_TRUE);

    /* Playback default volumes (HP/LO) */
    REG_WRITE(ES8388_DACCONTROL24, 0x1E);
    REG_WRITE(ES8388_DACCONTROL25, 0x1E);

    REG_WRITE(ES8388_DACCONTROL26, 0x1E);
    REG_WRITE(ES8388_DACCONTROL27, 0x1E);

    /* simple liveness check (optional) */
    rt_uint8_t who = reg_read(ES8388_CONTROL1);
    if (who == 0xFF)
    {
        rt_kprintf("ES8388: init done but I2C read still failing, check wiring/power/addr\n");
        /* continue, retries will keep working during runtime */
    }

    return RT_EOK;
}

rt_err_t es8388_start(enum es8388_mode mode)
{
    /* Toggle CHIPPOWER to ensure clocks are latched after reconfig */
    REG_WRITE(ES8388_CHIPPOWER, 0xF0);
    REG_WRITE(ES8388_CHIPPOWER, 0x00);

    if (mode == ES_MODE_ADC || mode == ES_MODE_DAC_ADC || mode == ES_MODE_LINE)
    {
        /* Fully power up ADC (MICBIAS inside) — should be called when I2S clocks active */
        REG_WRITE(ES8388_ADCPOWER, 0x00);
    }

    if (mode == ES_MODE_DAC || mode == ES_MODE_DAC_ADC || mode == ES_MODE_LINE)
    {
        REG_WRITE(ES8388_DACPOWER, 0x3C);   /* enable DAC & outs */
        es8388_set_voice_mute(RT_FALSE);    /* unmute */
    }

    return RT_EOK;
}

rt_err_t es8388_stop(enum es8388_mode mode)
{
    if (mode == ES_MODE_DAC || mode == ES_MODE_DAC_ADC)
    {
        es8388_set_voice_mute(RT_TRUE);
        REG_WRITE(ES8388_DACPOWER, 0x00);
    }
    if (mode == ES_MODE_ADC || mode == ES_MODE_DAC_ADC)
    {
        REG_WRITE(ES8388_ADCPOWER, 0xFF);
    }
    if (mode == ES_MODE_LINE)
    {
        /* example line path disable if used */
        REG_WRITE(ES8388_DACCONTROL21, 0x80);
        REG_WRITE(ES8388_DACCONTROL16, 0x00);
        REG_WRITE(ES8388_DACCONTROL17, 0x90);
        REG_WRITE(ES8388_DACCONTROL20, 0x90);
    }
    return RT_EOK;
}

rt_err_t es8388_fmt_set(enum es8388_mode mode, enum es8388_format fmt)
{
    rt_uint8_t v;
    if (mode == ES_MODE_ADC || mode == ES_MODE_DAC_ADC)
    {
        v = reg_read(ES8388_ADCCONTROL4);
        if (v != 0xFF)
        {
            v = (v & 0xFC) | (fmt & 0x03);
            REG_WRITE(ES8388_ADCCONTROL4, v);
        }
    }
    if (mode == ES_MODE_DAC || mode == ES_MODE_DAC_ADC)
    {
        v = reg_read(ES8388_DACCONTROL1);
        if (v != 0xFF)
        {
            v = (v & 0xF9) | ((fmt & 0x03) << 1);
            REG_WRITE(ES8388_DACCONTROL1, v);
        }
    }
    return RT_EOK;
}

void es8388_volume_set(rt_uint8_t volume)
{
    /* Map 0..100 -> ES8388 0..192 linearly */
    if (volume > 100) volume = 100;
    uint32_t code = 192 * (uint32_t)(100 - volume) / 100;
    REG_WRITE(ES8388_DACCONTROL4, (rt_uint8_t)code);
    REG_WRITE(ES8388_DACCONTROL5, (rt_uint8_t)code);
}

rt_uint8_t es8388_volume_get(void)
{
    rt_uint8_t v = reg_read(ES8388_DACCONTROL4);
    if (v == 0xFF) return 0;
    if (v > 192) v = 192;
    return (rt_uint8_t)(100 - (v * 100 / 192));
}

/* Quick helper: set mic route LIN1 + RIN2 and modest volumes */
void estest(void)
{
    REG_WRITE(ES8388_ADCCONTROL1,0x88);
    REG_WRITE(ES8388_ADCCONTROL2,0x14); /* LIN1 + RIN2 */
    REG_WRITE(ES8388_ADCCONTROL8,0x00);
    REG_WRITE(ES8388_ADCCONTROL9,0x00);
    REG_WRITE(ES8388_DACCONTROL24,33);
    REG_WRITE(ES8388_DACCONTROL25,33);
}
MSH_CMD_EXPORT(estest, es8388 mic quick set);

/* -------- ES8388 register dump -------- */

#ifndef ES8388_REG_START
#define ES8388_REG_START 0x00
#endif

#ifndef ES8388_REG_END
#define ES8388_REG_END   0x3F
#endif

typedef struct
{
    rt_uint8_t addr;
    const char *name;
} es8388_reg_name_t;

static const es8388_reg_name_t es8388_reg_names[] =
{
    { ES8388_CONTROL1,     "CONTROL1"     },
    { ES8388_CONTROL2,     "CONTROL2"     },
    { ES8388_CHIPPOWER,    "CHIPPOWER"    },
    { ES8388_MASTERMODE,   "MASTERMODE"   },

    { ES8388_DACPOWER,     "DACPOWER"     },
    { ES8388_DACCONTROL1,  "DACCTRL1"     },
    { ES8388_DACCONTROL2,  "DACCTRL2"     },
    { ES8388_DACCONTROL3,  "DACCTRL3"     },
    { ES8388_DACCONTROL4,  "DACCTRL4"     },
    { ES8388_DACCONTROL5,  "DACCTRL5"     },
    { ES8388_DACCONTROL16, "DACCTRL16"    },
    { ES8388_DACCONTROL17, "DACCTRL17"    },
    { ES8388_DACCONTROL20, "DACCTRL20"    },
    { ES8388_DACCONTROL21, "DACCTRL21"    },
    { ES8388_DACCONTROL23, "DACCTRL23"    },
    { ES8388_DACCONTROL24, "DACCTRL24"    },
    { ES8388_DACCONTROL25, "DACCTRL25"    },

    { ES8388_ADCPOWER,     "ADCPOWER"     },
    { ES8388_ADCCONTROL1,  "ADCCTRL1"     },
    { ES8388_ADCCONTROL2,  "ADCCTRL2"     },
    { ES8388_ADCCONTROL3,  "ADCCTRL3"     },
    { ES8388_ADCCONTROL4,  "ADCCTRL4"     },
    { ES8388_ADCCONTROL5,  "ADCCTRL5"     },
    { ES8388_ADCCONTROL8,  "ADCCTRL8"     },
    { ES8388_ADCCONTROL9,  "ADCCTRL9"     },
};

static const char *es8388_reg_to_name(rt_uint8_t addr)
{
    for (size_t i = 0; i < sizeof(es8388_reg_names)/sizeof(es8388_reg_names[0]); i++)
    {
        if (es8388_reg_names[i].addr == addr)
            return es8388_reg_names[i].name;
    }
    return RT_NULL;
}

void es8388_dump_registers(void)
{
    RT_ASSERT(es_dev.i2c != RT_NULL);

    rt_kprintf("\nES8388 register dump [%02X..%02X]:\n", ES8388_REG_START, ES8388_REG_END);
    for (int addr = ES8388_REG_START; addr <= ES8388_REG_END; addr++)
    {
        rt_uint8_t val = reg_read((rt_uint8_t)addr);
        const char *name = es8388_reg_to_name((rt_uint8_t)addr);

        if (name)
            rt_kprintf("  [0x%02X] %-10s = 0x%02X\n", addr, name, val);
        else
            rt_kprintf("  [0x%02X]            = 0x%02X\n", addr, val);
    }
    rt_kprintf("ES8388 register dump done.\n\n");
}
MSH_CMD_EXPORT(es8388_dump_registers, dump all ES8388 registers);