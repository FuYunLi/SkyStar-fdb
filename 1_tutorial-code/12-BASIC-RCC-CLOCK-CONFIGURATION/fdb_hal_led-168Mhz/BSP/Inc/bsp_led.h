/**
 * @file    bsp_led.h
 * @author  LCKFB-YZH
 * @brief   天空星核心板与筑基学习板 LED 板级接口。
 */

#ifndef BSP_LED_H
#define BSP_LED_H

#include <stdbool.h>

typedef enum
{
    BSP_LED_CORE = 0,
    BSP_LED_FDB
} BSP_LED_Id;

void BSP_LED_AllOff(void);
void BSP_LED_Set(BSP_LED_Id led, bool on);
void BSP_LED_Toggle(BSP_LED_Id led);

#endif