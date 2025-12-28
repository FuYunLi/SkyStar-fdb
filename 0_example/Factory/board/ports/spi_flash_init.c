/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2018-11-27     SummerGift   add spi flash port file
 */

#include <rtthread.h>
#include "spi_flash.h"
#include "spi_flash_sfud.h"
#include <drv_spi.h>
#include <drv_gpio.h>

#if defined(BSP_USING_SPI_FLASH)

#define SPI_IMU_CS    GET_PIN(E, 7)
#define SPI_FLASH_CS   GET_PIN(E, 4)

static int rt_hw_spi_flash_init(void)
{
    __HAL_RCC_GPIOB_CLK_ENABLE();

    rt_pin_mode(SPI_IMU_CS, PIN_MODE_OUTPUT);
    rt_pin_mode(SPI_FLASH_CS, PIN_MODE_OUTPUT);

    rt_pin_write(SPI_IMU_CS, PIN_HIGH);
    rt_pin_write(SPI_FLASH_CS, PIN_HIGH);

    rt_hw_spi_device_attach("spi2", "spi20", GET_PIN(E, 4));

    //rt_hw_spi_device_attach("spi2", "spi20", GET_PIN(D, 11));

    if (RT_NULL == rt_sfud_flash_probe("W25Q128", "spi20"))
    {
        return -RT_ERROR;
    }

    return RT_EOK;
}
INIT_COMPONENT_EXPORT(rt_hw_spi_flash_init);


#endif

