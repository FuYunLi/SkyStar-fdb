/**
 * @file tkx_stm32f407.h
 * @author LCKFB-YZH
 * @brief STM32F407 GPIO 与 RCC 的最小寄存器定义。
 */

#ifndef TKX_STM32F407_H
#define TKX_STM32F407_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TKX_I  volatile const
#define TKX_O  volatile
#define TKX_IO volatile

typedef struct
{
    TKX_IO uint32_t MODER;       /* Offset 0x00. */
    TKX_IO uint32_t OTYPER;      /* Offset 0x04. */
    TKX_IO uint32_t OSPEEDR;     /* Offset 0x08. */
    TKX_IO uint32_t PUPDR;       /* Offset 0x0C. */
    TKX_I  uint32_t IDR;         /* Offset 0x10. */
    TKX_IO uint32_t ODR;         /* Offset 0x14. */
    TKX_O  uint32_t BSRR;        /* Offset 0x18. */
    TKX_IO uint32_t LCKR;        /* Offset 0x1C. */
    TKX_IO uint32_t AFR[2];      /* Offset 0x20-0x24. */
} GPIO_TypeDef;

typedef struct
{
    TKX_IO uint32_t CR;          /* Offset 0x00. */
    TKX_IO uint32_t PLLCFGR;     /* Offset 0x04. */
    TKX_IO uint32_t CFGR;        /* Offset 0x08. */
    TKX_IO uint32_t CIR;         /* Offset 0x0C. */
    TKX_IO uint32_t AHB1RSTR;    /* Offset 0x10. */
    TKX_IO uint32_t AHB2RSTR;    /* Offset 0x14. */
    TKX_IO uint32_t AHB3RSTR;    /* Offset 0x18. */
    uint32_t RESERVED0;          /* Offset 0x1C. */
    TKX_IO uint32_t APB1RSTR;    /* Offset 0x20. */
    TKX_IO uint32_t APB2RSTR;    /* Offset 0x24. */
    uint32_t RESERVED1[2];       /* Offset 0x28-0x2C. */
    TKX_IO uint32_t AHB1ENR;     /* Offset 0x30. */
} RCC_TypeDef;

#define PERIPH_BASE          (0x40000000UL)
#define AHB1PERIPH_BASE      (PERIPH_BASE + 0x00020000UL)

#define GPIOA_BASE           (AHB1PERIPH_BASE + 0x0000UL)
#define GPIOB_BASE           (AHB1PERIPH_BASE + 0x0400UL)
#define GPIOC_BASE           (AHB1PERIPH_BASE + 0x0800UL)
#define GPIOD_BASE           (AHB1PERIPH_BASE + 0x0C00UL)
#define GPIOE_BASE           (AHB1PERIPH_BASE + 0x1000UL)
#define GPIOF_BASE           (AHB1PERIPH_BASE + 0x1400UL)
#define GPIOG_BASE           (AHB1PERIPH_BASE + 0x1800UL)
#define GPIOH_BASE           (AHB1PERIPH_BASE + 0x1C00UL)
#define GPIOI_BASE           (AHB1PERIPH_BASE + 0x2000UL)
#define RCC_BASE             (AHB1PERIPH_BASE + 0x3800UL)

#define GPIOA                ((GPIO_TypeDef *)GPIOA_BASE)
#define GPIOB                ((GPIO_TypeDef *)GPIOB_BASE)
#define GPIOC                ((GPIO_TypeDef *)GPIOC_BASE)
#define GPIOD                ((GPIO_TypeDef *)GPIOD_BASE)
#define GPIOE                ((GPIO_TypeDef *)GPIOE_BASE)
#define GPIOF                ((GPIO_TypeDef *)GPIOF_BASE)
#define GPIOG                ((GPIO_TypeDef *)GPIOG_BASE)
#define GPIOH                ((GPIO_TypeDef *)GPIOH_BASE)
#define GPIOI                ((GPIO_TypeDef *)GPIOI_BASE)
#define RCC                  ((RCC_TypeDef *)RCC_BASE)

#define RCC_AHB1ENR_GPIOAEN  (1UL << 0U)
#define RCC_AHB1ENR_GPIOBEN  (1UL << 1U)
#define RCC_AHB1ENR_GPIOCEN  (1UL << 2U)
#define RCC_AHB1ENR_GPIODEN  (1UL << 3U)
#define RCC_AHB1ENR_GPIOEEN  (1UL << 4U)
#define RCC_AHB1ENR_GPIOFEN  (1UL << 5U)
#define RCC_AHB1ENR_GPIOGEN  (1UL << 6U)
#define RCC_AHB1ENR_GPIOHEN  (1UL << 7U)
#define RCC_AHB1ENR_GPIOIEN  (1UL << 8U)

#if defined(__cplusplus) && (__cplusplus >= 201103L)
static_assert(offsetof(GPIO_TypeDef, BSRR) == 0x18U,
              "GPIO BSRR offset mismatch");
static_assert(offsetof(GPIO_TypeDef, AFR) == 0x20U,
              "GPIO AFR offset mismatch");
static_assert(offsetof(RCC_TypeDef, AHB1ENR) == 0x30U,
              "RCC AHB1ENR offset mismatch");
#elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
_Static_assert(offsetof(GPIO_TypeDef, BSRR) == 0x18U,
               "GPIO BSRR offset mismatch");
_Static_assert(offsetof(GPIO_TypeDef, AFR) == 0x20U,
               "GPIO AFR offset mismatch");
_Static_assert(offsetof(RCC_TypeDef, AHB1ENR) == 0x30U,
               "RCC AHB1ENR offset mismatch");
#endif

#ifdef __cplusplus
}
#endif

#endif /* TKX_STM32F407_H */

