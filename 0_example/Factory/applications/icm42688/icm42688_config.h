#ifndef ICM42688_CONFIG_H__
#define ICM42688_CONFIG_H__

#include "rtthread.h"
#ifndef RT_USING_NANO
#include <rtdevice.h>
#endif /* RT_USING_NANO */

#include "drv_gpio.h"


/* SPI 总线与设备命名（遵循 spix / spixy 习惯） */
#define ICM42688_SPI_BUS_NAME     "spi2"
#define ICM42688_SPI_DEVICE_NAME  "spi21"

/* 片选引脚（基于 PIN 框架），示例 PB12 */
#define ICM42688_CS_PIN           GET_PIN(E, 7)

/* SPI 工作参数 */
#define ICM42688_SPI_MAX_HZ       (10 * 1000 * 1000)

/* SPI 模式：ICM-42688 常用 Mode 0；若连不通可试 RT_SPI_MODE_3 */
#define ICM42688_SPI_MODE         RT_SPI_MODE_0  /* 可改为 RT_SPI_MODE_3 */

/* 可选：开启简单日志 */
#define ICM42688_DEBUG_LOG        1

#endif /* ICM42688_CONFIG_H__ */