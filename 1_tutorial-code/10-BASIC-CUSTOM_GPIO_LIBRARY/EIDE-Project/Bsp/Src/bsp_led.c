/**
 * @file bsp_led.c
 * @author LCKFB-YZH
 * @brief 天空星核心板与筑基学习板 LED 板级实现。
 */

#include "bsp_led.h"

typedef struct
{
    GPIO_TypeDef *Port;
    uint32_t Pin;
    TK_GPIO_PinState ActiveState;
} BSP_LED_Descriptor;

static const BSP_LED_Descriptor s_leds[BSP_LED_COUNT] =
{
    {GPIOB, TK_GPIO_PIN_2, TK_GPIO_PIN_SET},
    {GPIOB, TK_GPIO_PIN_8, TK_GPIO_PIN_RESET}
};

void BSP_LED_Init(void)
{
    TK_GPIO_InitTypeDef init = {0};

    TK_GPIO_ClockEnable(GPIOB);

    /* Preload the inactive levels before changing MODER to output. */
    TK_GPIO_WritePin(GPIOB, TK_GPIO_PIN_2, TK_GPIO_PIN_RESET);
    TK_GPIO_WritePin(GPIOB, TK_GPIO_PIN_8, TK_GPIO_PIN_SET);

    init.Pin = TK_GPIO_PIN_2 | TK_GPIO_PIN_8;
    init.Mode = TK_GPIO_MODE_OUTPUT_PP;
    init.Pull = TK_GPIO_NOPULL;
    init.Speed = TK_GPIO_SPEED_LOW;
    init.Alternate = TK_GPIO_AF_0;
    TK_GPIO_Init(GPIOB, &init);
}

void BSP_LED_Set(BSP_LED_Id led, uint32_t is_on)
{
    TK_GPIO_PinState state;

    if (led >= BSP_LED_COUNT)
    {
        return;
    }

    state = s_leds[led].ActiveState;
    if (is_on == 0UL)
    {
        state = (state == TK_GPIO_PIN_SET) ?
                TK_GPIO_PIN_RESET : TK_GPIO_PIN_SET;
    }

    TK_GPIO_WritePin(s_leds[led].Port, s_leds[led].Pin, state);
}

void BSP_LED_Toggle(BSP_LED_Id led)
{
    if (led >= BSP_LED_COUNT)
    {
        return;
    }

    TK_GPIO_TogglePin(s_leds[led].Port, s_leds[led].Pin);
}

