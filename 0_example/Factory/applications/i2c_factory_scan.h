/*
 * Copyright (c) 2025 LCKFB-YZH
 * I2C Factory Scan Public Header
 */

#ifndef __I2C_FACTORY_SCAN_H__
#define __I2C_FACTORY_SCAN_H__

#include <rtthread.h>

/* I2C 扫描结果位图容器 */
typedef struct
{
    /* bit[n]=1 means address (0x00~0x7F) found */
    rt_uint8_t present_bitmap[16]; /* 16*8 = 128 bits */
} i2c_scan_result_t;

/* 核心扫描函数 */
rt_err_t i2c_scan_bus(const char *bus_name, i2c_scan_result_t *out_result);

/* 辅助宏：检查结果中某个地址是否存在 */
#define I2C_SCAN_IS_DEV_PRESENT(res, addr) \
    ((res).present_bitmap[(addr) >> 3] & (1u << ((addr) & 0x7)))

#endif /* __I2C_FACTORY_SCAN_H__ */