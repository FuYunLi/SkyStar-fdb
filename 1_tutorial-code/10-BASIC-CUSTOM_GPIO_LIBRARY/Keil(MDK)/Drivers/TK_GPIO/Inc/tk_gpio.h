/**
 * @file tk_gpio.h
 * @author LCKFB-YZH
 * @brief 教学用 STM32F407 GPIO 驱动接口。
 */

#ifndef TK_GPIO_H
#define TK_GPIO_H

#include "tkx_stm32f407.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    TK_GPIO_PIN_RESET = 0U,
    TK_GPIO_PIN_SET = 1U
} TK_GPIO_PinState;

#define TK_GPIO_PIN_0         (1UL << 0U)
#define TK_GPIO_PIN_1         (1UL << 1U)
#define TK_GPIO_PIN_2         (1UL << 2U)
#define TK_GPIO_PIN_3         (1UL << 3U)
#define TK_GPIO_PIN_4         (1UL << 4U)
#define TK_GPIO_PIN_5         (1UL << 5U)
#define TK_GPIO_PIN_6         (1UL << 6U)
#define TK_GPIO_PIN_7         (1UL << 7U)
#define TK_GPIO_PIN_8         (1UL << 8U)
#define TK_GPIO_PIN_9         (1UL << 9U)
#define TK_GPIO_PIN_10        (1UL << 10U)
#define TK_GPIO_PIN_11        (1UL << 11U)
#define TK_GPIO_PIN_12        (1UL << 12U)
#define TK_GPIO_PIN_13        (1UL << 13U)
#define TK_GPIO_PIN_14        (1UL << 14U)
#define TK_GPIO_PIN_15        (1UL << 15U)
#define TK_GPIO_PIN_ALL       (0xFFFFUL)

#define TK_GPIO_MODE_INPUT       (0x00000000UL)
#define TK_GPIO_MODE_OUTPUT_PP   (0x00000001UL)
#define TK_GPIO_MODE_OUTPUT_OD   (0x00000011UL)
#define TK_GPIO_MODE_AF_PP       (0x00000002UL)
#define TK_GPIO_MODE_AF_OD       (0x00000012UL)
#define TK_GPIO_MODE_ANALOG      (0x00000003UL)

#define TK_GPIO_NOPULL           (0x00000000UL)
#define TK_GPIO_PULLUP           (0x00000001UL)
#define TK_GPIO_PULLDOWN         (0x00000002UL)

#define TK_GPIO_SPEED_LOW        (0x00000000UL)
#define TK_GPIO_SPEED_MEDIUM     (0x00000001UL)
#define TK_GPIO_SPEED_HIGH       (0x00000002UL)
#define TK_GPIO_SPEED_VERY_HIGH  (0x00000003UL)

#define TK_GPIO_AF_0             (0x00000000UL)
#define TK_GPIO_AF_1             (0x00000001UL)
#define TK_GPIO_AF_2             (0x00000002UL)
#define TK_GPIO_AF_3             (0x00000003UL)
#define TK_GPIO_AF_4             (0x00000004UL)
#define TK_GPIO_AF_5             (0x00000005UL)
#define TK_GPIO_AF_6             (0x00000006UL)
#define TK_GPIO_AF_7             (0x00000007UL)
#define TK_GPIO_AF_8             (0x00000008UL)
#define TK_GPIO_AF_9             (0x00000009UL)
#define TK_GPIO_AF_10            (0x0000000AUL)
#define TK_GPIO_AF_11            (0x0000000BUL)
#define TK_GPIO_AF_12            (0x0000000CUL)
#define TK_GPIO_AF_13            (0x0000000DUL)
#define TK_GPIO_AF_14            (0x0000000EUL)
#define TK_GPIO_AF_15            (0x0000000FUL)

typedef struct
{
    uint32_t Pin;
    uint32_t Mode;
    uint32_t Pull;
    uint32_t Speed;
    uint32_t Alternate;
} TK_GPIO_InitTypeDef;

void TK_GPIO_ClockEnable(GPIO_TypeDef *GPIOx);
void TK_GPIO_Init(GPIO_TypeDef *GPIOx,
                  const TK_GPIO_InitTypeDef *GPIO_Init);
void TK_GPIO_DeInit(GPIO_TypeDef *GPIOx, uint32_t GPIO_Pin);
void TK_GPIO_WritePin(GPIO_TypeDef *GPIOx,
                      uint32_t GPIO_Pin,
                      TK_GPIO_PinState PinState);
TK_GPIO_PinState TK_GPIO_ReadPin(GPIO_TypeDef *GPIOx,
                                 uint32_t GPIO_Pin);
void TK_GPIO_TogglePin(GPIO_TypeDef *GPIOx, uint32_t GPIO_Pin);

#ifdef __cplusplus
}
#endif

#endif /* TK_GPIO_H */

