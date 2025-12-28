/*
 * Copyright (c) 2025, LCKFB-YZH
 * Porting implementation for STM32 + RT-Thread
 */

#include "st7789_port.h"
#include "drv_spi.h" 

static struct rt_spi_device *spi_dev_lcd;

/* 初始化硬件端口和 SPI 设备 */
rt_err_t st7789_port_init(const char *bus_name, const char *dev_name)
{
    rt_err_t res;

    /* 1. 配置 GPIO 模式 */
    rt_pin_mode(ST7789_PIN_DC, PIN_MODE_OUTPUT);
    rt_pin_mode(ST7789_PIN_RST, PIN_MODE_OUTPUT);
    rt_pin_mode(ST7789_PIN_BL, PIN_MODE_OUTPUT);

    /* 初始状态 */
    rt_pin_write(ST7789_PIN_DC, PIN_HIGH);
    rt_pin_write(ST7789_PIN_RST, PIN_HIGH);
    rt_pin_write(ST7789_PIN_BL, PIN_LOW);

    /* 2. 挂载 SPI 设备到总线 */
    // 注意：rt_hw_spi_device_attach 会自动初始化 CS 引脚
    res = rt_hw_spi_device_attach(bus_name, dev_name, ST7789_PIN_CS);
    if (res != RT_EOK)
    {
        rt_kprintf("[ST7789] Failed to attach SPI device %s to %s\n", dev_name, bus_name);
        return res;
    }

    /* 3. 查找设备句柄 */
    spi_dev_lcd = (struct rt_spi_device *)rt_device_find(dev_name);
    if (!spi_dev_lcd)
    {
        rt_kprintf("[ST7789] Failed to find SPI device %s\n", dev_name);
        return RT_ERROR;
    }

    /* 4. 配置 SPI 参数 */
    struct rt_spi_configuration cfg;
    cfg.data_width = 8;
    cfg.mode = RT_SPI_MASTER | RT_SPI_MODE_0 | RT_SPI_MSB; 
    cfg.max_hz = 42 * 1000 * 1000; /* ST7789 允许 50MHz+，STM32F4 SPI1 最高 42MHz 或 84MHz */
    
    res = rt_spi_configure(spi_dev_lcd, &cfg);
    if (res != RT_EOK)
    {
        rt_kprintf("[ST7789] Failed to configure SPI\n");
    }

    return res;
}

void st7789_port_dc_set(void)
{
    rt_pin_write(ST7789_PIN_DC, PIN_HIGH);
}

void st7789_port_dc_clr(void)
{
    rt_pin_write(ST7789_PIN_DC, PIN_LOW);
}

void st7789_port_reset_set(void)
{
    rt_pin_write(ST7789_PIN_RST, PIN_HIGH);
}

void st7789_port_reset_clr(void)
{
    rt_pin_write(ST7789_PIN_RST, PIN_LOW);
}

void st7789_port_backlight_on(void)
{
    rt_pin_write(ST7789_PIN_BL, PIN_LOW);
    /* 如果使用 PWM 背光，请在此处调用 PWM 驱动接口 */
}

void st7789_port_backlight_off(void)
{
    rt_pin_write(ST7789_PIN_BL, PIN_HIGH);
}

/* 
 * 核心发送函数
 * 如果开启了 BSP_SPI1_TX_USING_DMA，rt_spi_send 内部会自动使用 DMA。
 * 此函数会阻塞当前线程，直到 DMA 传输完成，期间 CPU 会调度其他线程运行。
 */
rt_err_t st7789_port_spi_tx(const uint8_t *data, size_t len)
{
    if (len == 0) return RT_EOK;
    // rt_spi_send 会自动拉低 CS，发送完自动拉高 CS
    return rt_spi_send(spi_dev_lcd, data, len);
}