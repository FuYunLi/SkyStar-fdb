/*
 * Copyright (c) 2025, LCKFB-YZH
 * Porting layer for ST7789 on RT-Thread
 */

#ifndef __ST7789_PORT_H__
#define __ST7789_PORT_H__

#include <rtthread.h>
#include <rtdevice.h>
#include <board.h>
#include <drv_gpio.h>

/*================ 硬件引脚配置 ================*/
/* 请根据实际电路修改引脚定义 */
#define ST7789_PIN_DC     GET_PIN(D, 14)  /* 数据/命令选择引脚 */
#define ST7789_PIN_RST    GET_PIN(E, 1)   /* 复位引脚 */
#define ST7789_PIN_CS     GET_PIN(E, 14)  /* 片选引脚 */
#define ST7789_PIN_BL     GET_PIN(B, 8)  /* 背光引脚 */

/* SPI 总线名称，必须与系统注册的一致，如 "spi1" */
#define ST7789_SPI_BUS_NAME   "spi1"
/* 挂载到总线上的设备名称 */
#define ST7789_SPI_DEV_NAME   "spi10"

/*================ 接口声明 ================*/
rt_err_t st7789_port_init(const char *bus_name, const char *dev_name);
void st7789_port_dc_set(void);
void st7789_port_dc_clr(void);
void st7789_port_reset_set(void);
void st7789_port_reset_clr(void);
void st7789_port_backlight_on(void);
void st7789_port_backlight_off(void);

/* SPI 发送接口 */
rt_err_t st7789_port_spi_tx(const uint8_t *data, size_t len);

/* 延时接口 */
#define st7789_port_delay_ms(ms)   rt_thread_mdelay(ms)

#endif /* __ST7789_PORT_H__ */