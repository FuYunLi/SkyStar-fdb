/*
 * Copyright (c) 2025 LCKFB-YZH
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * RT-Thread I2C factory scan/check helpers for production test.
 */

#include <rtthread.h>
#include <rtdevice.h>

#include "i2c_factory_scan.h"

/* =========================
 * Board known I2C devices
 * ========================= */
typedef struct
{
    const char *name;
    rt_uint8_t addr7; /* 7-bit address */
} board_i2c_dev_t;

static const board_i2c_dev_t g_board_dev_list[] =
{
    { "ES8388",     0x10 },
    { "PCA9555",    0x20 },
    { "SD3078",     0x32 },
    { "AHT20",      0x38 },
    { "INA226",     0x40 },
    { "AT24C02",    0x50 },
};

#define BOARD_DEV_COUNT (sizeof(g_board_dev_list)/sizeof(g_board_dev_list[0]))

/* =========================
 * Low-level probe
 * =========================
 * Use rt_i2c_master_send with len=0 as address probe.
 * Many RT-Thread BSP drivers accept it as a pure address phase.
 * If your I2C driver requires at least 1 byte, see the note below.
 */
static rt_err_t i2c_probe_addr7(struct rt_i2c_bus_device *bus, rt_uint8_t addr7)
{
    if (!bus) return -RT_ERROR;

    /* Avoid reserved addresses (optional, but cleaner output) */
    if (addr7 < 0x08 || addr7 > 0x77)
        return -RT_EINVAL;

    rt_size_t ret = rt_i2c_master_send(bus, addr7, 0, RT_NULL, 0);
    return (ret == 0) ? RT_EOK : -RT_ERROR;
}

/* =========================
 * Scan result format
 * ========================= */
// typedef struct
// {
//     /* bit[n]=1 means address (0x00~0x7F) found */
//     rt_uint8_t present_bitmap[16]; /* 16*8 = 128 bits */
// } i2c_scan_result_t;

static void bitmap_set(rt_uint8_t *bmp, rt_uint8_t bit)
{
    bmp[bit >> 3] |= (1u << (bit & 0x7));
}

static int bitmap_get(const rt_uint8_t *bmp, rt_uint8_t bit)
{
    return (bmp[bit >> 3] & (1u << (bit & 0x7))) ? 1 : 0;
}

static void scan_result_clear(i2c_scan_result_t *r)
{
    rt_memset(r, 0, sizeof(*r));
}

/* =========================
 * Public API: scan bus
 * ========================= */
rt_err_t i2c_scan_bus(const char *bus_name, i2c_scan_result_t *out_result)
{
    if (!bus_name || !out_result) return -RT_EINVAL;

    struct rt_i2c_bus_device *bus = (struct rt_i2c_bus_device *)rt_device_find(bus_name);
    if (!bus)
        return -RT_ENOSYS;

    scan_result_clear(out_result);

    for (rt_uint8_t addr = 0x08; addr <= 0x77; addr++)
    {
        if (i2c_probe_addr7(bus, addr) == RT_EOK)
            bitmap_set(out_result->present_bitmap, addr);

        /* Avoid blocking too long; tune if needed */
        rt_thread_mdelay(1);
    }

    return RT_EOK;
}

/* Check if a specific 7-bit address exists on bus (fast probe). */
rt_err_t i2c_check_addr(const char *bus_name, rt_uint8_t addr7)
{
    struct rt_i2c_bus_device *bus = (struct rt_i2c_bus_device *)rt_device_find(bus_name);
    if (!bus) return -RT_ENOSYS;
    return i2c_probe_addr7(bus, addr7);
}

/* Determine whether a named board device exists by scanning/probing its address. */
rt_err_t i2c_check_board_device(const char *bus_name, const char *dev_name, rt_uint8_t *out_addr7)
{
    if (!bus_name || !dev_name) return -RT_EINVAL;

    for (rt_size_t i = 0; i < BOARD_DEV_COUNT; i++)
    {
        if (rt_strcasecmp(g_board_dev_list[i].name, dev_name) == 0)
        {
            if (out_addr7) *out_addr7 = g_board_dev_list[i].addr7;
            return i2c_check_addr(bus_name, g_board_dev_list[i].addr7);
        }
    }
    return -RT_EINVAL;
}

/* =========================
 * msh command: i2c_scan [bus]
 * e.g. i2c_scan i2c1
 * ========================= */
static void print_scan_table(const i2c_scan_result_t *r)
{
    rt_kprintf("     00 01 02 03 04 05 06 07 08 09 0A 0B 0C 0D 0E 0F\n");
    for (rt_uint8_t row = 0; row < 0x80; row += 0x10)
    {
        rt_kprintf("%02X: ", row);

        for (rt_uint8_t col = 0; col < 0x10; col++)
        {
            rt_uint8_t a = row + col;
            if (a < 0x08 || a > 0x77)
            {
                rt_kprintf(" --");
                continue;
            }

            if (bitmap_get(r->present_bitmap, a))
                rt_kprintf(" %02X", a);
            else
                rt_kprintf(" --");
        }
        rt_kprintf("\n");
    }
}

static void i2c_scan_cmd(int argc, char **argv)
{
    const char *bus_name = "i2c1";
    if (argc >= 2) bus_name = argv[1];

    i2c_scan_result_t r;
    rt_err_t err = i2c_scan_bus(bus_name, &r);
    if (err != RT_EOK)
    {
        rt_kprintf("[i2c_scan] bus '%s' not found or scan failed, err=%d\n", bus_name, err);
        return;
    }

    rt_kprintf("[i2c_scan] bus=%s\n", bus_name);
    print_scan_table(&r);

    /* Print known devices status */
    rt_kprintf("\n[Known devices]\n");
    for (rt_size_t i = 0; i < BOARD_DEV_COUNT; i++)
    {
        rt_uint8_t addr = g_board_dev_list[i].addr7;
        rt_kprintf(" - %-8s @0x%02X : %s\n",
                   g_board_dev_list[i].name,
                   addr,
                   bitmap_get(r.present_bitmap, addr) ? "FOUND[OK]" : "MISS[ERROR]");
    }

    /* Print found list */
    rt_kprintf("\n[Found addresses]\n");
    int any = 0;
    for (rt_uint8_t addr = 0x08; addr <= 0x77; addr++)
    {
        if (bitmap_get(r.present_bitmap, addr))
        {
            rt_kprintf("0x%02X ", addr);
            any = 1;
        }
    }
    if (!any) rt_kprintf("(none)");
    rt_kprintf("\n");
}
MSH_CMD_EXPORT(i2c_scan_cmd, i2c_scan [bus] : scan i2c bus and print found/missing devices);

/* =========================
 * msh command: i2c_check <name|addr> [bus]
 * Examples:
 *   i2c_check aht20 i2c1
 *   i2c_check 0x38
 *   i2c_check 56 i2c1
 * ========================= */
static int parse_addr7(const char *s, rt_uint8_t *out_addr7)
{
    if (!s || !out_addr7) return -1;

    /* try hex "0x.." or decimal */
    char *end = RT_NULL;
    long val = 0;

    if (rt_strncmp(s, "0x", 2) == 0 || rt_strncmp(s, "0X", 2) == 0)
        val = strtol(s, &end, 16);
    else
        val = strtol(s, &end, 10);

    if (end == s || val < 0 || val > 0x7F)
        return -1;

    *out_addr7 = (rt_uint8_t)val;
    return 0;
}

static void i2c_check_cmd(int argc, char **argv)
{
    if (argc < 2)
    {
        rt_kprintf("Usage:\n");
        rt_kprintf("  i2c_check <name|addr> [bus]\n");
        rt_kprintf("Examples:\n");
        rt_kprintf("  i2c_check aht20 i2c1\n");
        rt_kprintf("  i2c_check 0x38\n");
        return;
    }

    const char *target = argv[1];
    const char *bus_name = "i2c1";
    if (argc >= 3) bus_name = argv[2];

    rt_uint8_t addr7 = 0;
    rt_err_t err;

    if (parse_addr7(target, &addr7) == 0)
    {
        err = i2c_check_addr(bus_name, addr7);
        rt_kprintf("[i2c_check] bus=%s addr=0x%02X => %s (err=%d)\n",
                   bus_name, addr7, (err == RT_EOK) ? "FOUND" : "MISS", err);
        return;
    }

    err = i2c_check_board_device(bus_name, target, &addr7);
    if (err == -RT_EINVAL)
    {
        rt_kprintf("[i2c_check] unknown device name '%s'\n", target);
        rt_kprintf("Known names: ");
        for (rt_size_t i = 0; i < BOARD_DEV_COUNT; i++)
            rt_kprintf("%s%s", g_board_dev_list[i].name, (i + 1 < BOARD_DEV_COUNT) ? ", " : "\n");
        return;
    }

    rt_kprintf("[i2c_check] bus=%s dev=%s addr=0x%02X => %s (err=%d)\n",
               bus_name, target, addr7, (err == RT_EOK) ? "FOUND" : "MISS", err);
}
MSH_CMD_EXPORT(i2c_check_cmd, i2c_check <name|addr> [bus] : check one device by name or address);