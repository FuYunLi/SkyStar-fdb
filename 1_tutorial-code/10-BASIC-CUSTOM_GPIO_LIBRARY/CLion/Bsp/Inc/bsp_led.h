/**
 * @file bsp_led.h
 * @author LCKFB-YZH
 * @brief 天空星核心板与筑基学习板 LED 板级接口。
 */

#ifndef BSP_LED_H
#define BSP_LED_H

#include "tk_gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    BSP_LED_CORE = 0U,
    BSP_LED_BASE,
    BSP_LED_COUNT
} BSP_LED_Id;

void BSP_LED_Init(void);
void BSP_LED_Set(BSP_LED_Id led, uint32_t is_on);
void BSP_LED_Toggle(BSP_LED_Id led);

#ifdef __cplusplus
}
#endif

#endif /* BSP_LED_H */

