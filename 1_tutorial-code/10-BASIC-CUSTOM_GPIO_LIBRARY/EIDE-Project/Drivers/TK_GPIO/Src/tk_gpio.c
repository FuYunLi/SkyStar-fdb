/**
 * @file tk_gpio.c
 * @author LCKFB-YZH
 * @brief 教学用 STM32F407 GPIO 驱动实现。
 */

#include "tk_gpio.h"

#define TK_GPIO_MODE_FIELD_MASK  (0x3UL)
#define TK_GPIO_TYPE_FIELD_MASK  (0x10UL)
#define TK_GPIO_FIELD_2BIT_MASK  (0x3UL)
#define TK_GPIO_FIELD_4BIT_MASK  (0xFUL)
#define TK_GPIO_PIN_COUNT        (16U)

static uint32_t TK_GPIO_IsValidInstance(const GPIO_TypeDef *GPIOx)
{
    return ((GPIOx == GPIOA) || (GPIOx == GPIOB) ||
            (GPIOx == GPIOC) || (GPIOx == GPIOD) ||
            (GPIOx == GPIOE) || (GPIOx == GPIOF) ||
            (GPIOx == GPIOG) || (GPIOx == GPIOH) ||
            (GPIOx == GPIOI)) ? 1UL : 0UL;
}

static uint32_t TK_GPIO_IsValidPinMask(uint32_t GPIO_Pin)
{
    return ((GPIO_Pin != 0UL) &&
            ((GPIO_Pin & ~TK_GPIO_PIN_ALL) == 0UL)) ? 1UL : 0UL;
}

static uint32_t TK_GPIO_IsValidMode(uint32_t Mode)
{
    return ((Mode == TK_GPIO_MODE_INPUT) ||
            (Mode == TK_GPIO_MODE_OUTPUT_PP) ||
            (Mode == TK_GPIO_MODE_OUTPUT_OD) ||
            (Mode == TK_GPIO_MODE_AF_PP) ||
            (Mode == TK_GPIO_MODE_AF_OD) ||
            (Mode == TK_GPIO_MODE_ANALOG)) ? 1UL : 0UL;
}

static uint32_t TK_GPIO_IsAlternateMode(uint32_t Mode)
{
    return (((Mode & TK_GPIO_MODE_FIELD_MASK) ==
             (TK_GPIO_MODE_AF_PP & TK_GPIO_MODE_FIELD_MASK))) ? 1UL : 0UL;
}

static uint32_t TK_GPIO_IsOutputOrAlternateMode(uint32_t Mode)
{
    const uint32_t mode_field = Mode & TK_GPIO_MODE_FIELD_MASK;

    return ((mode_field ==
             (TK_GPIO_MODE_OUTPUT_PP & TK_GPIO_MODE_FIELD_MASK)) ||
            (mode_field ==
             (TK_GPIO_MODE_AF_PP & TK_GPIO_MODE_FIELD_MASK))) ? 1UL : 0UL;
}

static uint32_t TK_GPIO_GetClockMask(const GPIO_TypeDef *GPIOx)
{
    uint32_t clock_mask = 0UL;

    if (GPIOx == GPIOA)
    {
        clock_mask = RCC_AHB1ENR_GPIOAEN;
    }
    else if (GPIOx == GPIOB)
    {
        clock_mask = RCC_AHB1ENR_GPIOBEN;
    }
    else if (GPIOx == GPIOC)
    {
        clock_mask = RCC_AHB1ENR_GPIOCEN;
    }
    else if (GPIOx == GPIOD)
    {
        clock_mask = RCC_AHB1ENR_GPIODEN;
    }
    else if (GPIOx == GPIOE)
    {
        clock_mask = RCC_AHB1ENR_GPIOEEN;
    }
    else if (GPIOx == GPIOF)
    {
        clock_mask = RCC_AHB1ENR_GPIOFEN;
    }
    else if (GPIOx == GPIOG)
    {
        clock_mask = RCC_AHB1ENR_GPIOGEN;
    }
    else if (GPIOx == GPIOH)
    {
        clock_mask = RCC_AHB1ENR_GPIOHEN;
    }
    else if (GPIOx == GPIOI)
    {
        clock_mask = RCC_AHB1ENR_GPIOIEN;
    }
    else
    {
        /* Invalid instances are rejected by the caller. */
    }

    return clock_mask;
}

void TK_GPIO_ClockEnable(GPIO_TypeDef *GPIOx)
{
    uint32_t clock_mask;

    if (TK_GPIO_IsValidInstance(GPIOx) == 0UL)
    {
        return;
    }

    clock_mask = TK_GPIO_GetClockMask(GPIOx);
    RCC->AHB1ENR |= clock_mask;

    /* Read back once so the clock is active before GPIO access. */
    (void)RCC->AHB1ENR;
}

void TK_GPIO_Init(GPIO_TypeDef *GPIOx,
                  const TK_GPIO_InitTypeDef *GPIO_Init)
{
    uint32_t position;
    uint32_t mode_field;

    if ((GPIO_Init == NULL) ||
        (TK_GPIO_IsValidInstance(GPIOx) == 0UL) ||
        (TK_GPIO_IsValidPinMask(GPIO_Init->Pin) == 0UL) ||
        (TK_GPIO_IsValidMode(GPIO_Init->Mode) == 0UL) ||
        (GPIO_Init->Pull > TK_GPIO_PULLDOWN) ||
        (GPIO_Init->Speed > TK_GPIO_SPEED_VERY_HIGH) ||
        ((TK_GPIO_IsAlternateMode(GPIO_Init->Mode) != 0UL) &&
         (GPIO_Init->Alternate > TK_GPIO_AF_15)))
    {
        return;
    }

    mode_field = GPIO_Init->Mode & TK_GPIO_MODE_FIELD_MASK;

    for (position = 0U; position < TK_GPIO_PIN_COUNT; ++position)
    {
        const uint32_t pin_mask = 1UL << position;
        const uint32_t shift_2bit = position * 2U;
        uint32_t temp;

        if ((GPIO_Init->Pin & pin_mask) == 0UL)
        {
            continue;
        }

        if (TK_GPIO_IsOutputOrAlternateMode(GPIO_Init->Mode) != 0UL)
        {
            temp = GPIOx->OSPEEDR;
            temp &= ~(TK_GPIO_FIELD_2BIT_MASK << shift_2bit);
            temp |= GPIO_Init->Speed << shift_2bit;
            GPIOx->OSPEEDR = temp;

            temp = GPIOx->OTYPER;
            temp &= ~pin_mask;
            temp |= ((GPIO_Init->Mode & TK_GPIO_TYPE_FIELD_MASK) >> 4U)
                    << position;
            GPIOx->OTYPER = temp;
        }

        temp = GPIOx->PUPDR;
        temp &= ~(TK_GPIO_FIELD_2BIT_MASK << shift_2bit);
        if (mode_field != TK_GPIO_MODE_ANALOG)
        {
            temp |= GPIO_Init->Pull << shift_2bit;
        }
        GPIOx->PUPDR = temp;

        if (TK_GPIO_IsAlternateMode(GPIO_Init->Mode) != 0UL)
        {
            const uint32_t afr_index = position >> 3U;
            const uint32_t afr_shift = (position & 0x7U) * 4U;

            temp = GPIOx->AFR[afr_index];
            temp &= ~(TK_GPIO_FIELD_4BIT_MASK << afr_shift);
            temp |= GPIO_Init->Alternate << afr_shift;
            GPIOx->AFR[afr_index] = temp;
        }

        /* Switch the pin mode last to reduce output transients. */
        temp = GPIOx->MODER;
        temp &= ~(TK_GPIO_FIELD_2BIT_MASK << shift_2bit);
        temp |= mode_field << shift_2bit;
        GPIOx->MODER = temp;
    }
}

void TK_GPIO_DeInit(GPIO_TypeDef *GPIOx, uint32_t GPIO_Pin)
{
    uint32_t position;

    if ((TK_GPIO_IsValidInstance(GPIOx) == 0UL) ||
        (TK_GPIO_IsValidPinMask(GPIO_Pin) == 0UL))
    {
        return;
    }

    for (position = 0U; position < TK_GPIO_PIN_COUNT; ++position)
    {
        const uint32_t pin_mask = 1UL << position;
        const uint32_t shift_2bit = position * 2U;
        const uint32_t afr_index = position >> 3U;
        const uint32_t afr_shift = (position & 0x7U) * 4U;
        uint32_t temp;

        if ((GPIO_Pin & pin_mask) == 0UL)
        {
            continue;
        }

        /* Release the pin first, then clear the remaining configuration. */
        temp = GPIOx->MODER;
        temp &= ~(TK_GPIO_FIELD_2BIT_MASK << shift_2bit);
        GPIOx->MODER = temp;

        temp = GPIOx->AFR[afr_index];
        temp &= ~(TK_GPIO_FIELD_4BIT_MASK << afr_shift);
        GPIOx->AFR[afr_index] = temp;

        temp = GPIOx->PUPDR;
        temp &= ~(TK_GPIO_FIELD_2BIT_MASK << shift_2bit);
        GPIOx->PUPDR = temp;

        GPIOx->OTYPER &= ~pin_mask;

        temp = GPIOx->OSPEEDR;
        temp &= ~(TK_GPIO_FIELD_2BIT_MASK << shift_2bit);
        GPIOx->OSPEEDR = temp;
    }
}

void TK_GPIO_WritePin(GPIO_TypeDef *GPIOx,
                      uint32_t GPIO_Pin,
                      TK_GPIO_PinState PinState)
{
    if ((TK_GPIO_IsValidInstance(GPIOx) == 0UL) ||
        (TK_GPIO_IsValidPinMask(GPIO_Pin) == 0UL) ||
        ((PinState != TK_GPIO_PIN_RESET) &&
         (PinState != TK_GPIO_PIN_SET)))
    {
        return;
    }

    if (PinState == TK_GPIO_PIN_SET)
    {
        GPIOx->BSRR = GPIO_Pin;
    }
    else
    {
        GPIOx->BSRR = GPIO_Pin << 16U;
    }
}

TK_GPIO_PinState TK_GPIO_ReadPin(GPIO_TypeDef *GPIOx,
                                 uint32_t GPIO_Pin)
{
    if ((TK_GPIO_IsValidInstance(GPIOx) == 0UL) ||
        (TK_GPIO_IsValidPinMask(GPIO_Pin) == 0UL))
    {
        return TK_GPIO_PIN_RESET;
    }

    return ((GPIOx->IDR & GPIO_Pin) != 0UL) ?
           TK_GPIO_PIN_SET : TK_GPIO_PIN_RESET;
}

void TK_GPIO_TogglePin(GPIO_TypeDef *GPIOx, uint32_t GPIO_Pin)
{
    uint32_t odr;
    uint32_t set_mask;
    uint32_t reset_mask;

    if ((TK_GPIO_IsValidInstance(GPIOx) == 0UL) ||
        (TK_GPIO_IsValidPinMask(GPIO_Pin) == 0UL))
    {
        return;
    }

    odr = GPIOx->ODR;
    set_mask = (~odr) & GPIO_Pin;
    reset_mask = odr & GPIO_Pin;
    GPIOx->BSRR = set_mask | (reset_mask << 16U);
}

