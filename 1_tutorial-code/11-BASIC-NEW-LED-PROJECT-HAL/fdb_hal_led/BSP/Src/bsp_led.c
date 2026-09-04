/**
 * @file    bsp_led.c
 * @author  LCKFB-YZH
 * @brief   隔离两颗 LED 相反的有效电平。
 */

#include "bsp_led.h"
#include "main.h"

void BSP_LED_AllOff(void)
{
    HAL_GPIO_WritePin(LED_CORE_GPIO_Port, LED_CORE_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LED_FDB_GPIO_Port, LED_FDB_Pin, GPIO_PIN_SET);
}

void BSP_LED_Set(BSP_LED_Id led, bool on)
{
    switch (led)
    {
        case BSP_LED_CORE:
            HAL_GPIO_WritePin(LED_CORE_GPIO_Port,
                              LED_CORE_Pin,
                              on ? GPIO_PIN_SET : GPIO_PIN_RESET);
            break;

        case BSP_LED_FDB:
            HAL_GPIO_WritePin(LED_FDB_GPIO_Port,
                              LED_FDB_Pin,
                              on ? GPIO_PIN_RESET : GPIO_PIN_SET);
            break;

        default:
            /* 无效 ID 不操作硬件，避免误改其他 GPIO。 */
            break;
    }
}

void BSP_LED_Toggle(BSP_LED_Id led)
{
    switch (led)
    {
        case BSP_LED_CORE:
            HAL_GPIO_TogglePin(LED_CORE_GPIO_Port, LED_CORE_Pin);
            break;

        case BSP_LED_FDB:
            HAL_GPIO_TogglePin(LED_FDB_GPIO_Port, LED_FDB_Pin);
            break;

        default:
            break;
    }
}