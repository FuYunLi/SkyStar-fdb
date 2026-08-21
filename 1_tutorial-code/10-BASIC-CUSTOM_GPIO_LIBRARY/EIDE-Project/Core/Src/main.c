/**
 * @file main.c
 * @author LCKFB-YZH
 * @brief 使用自制 GPIO 库控制两颗不同有效电平的 LED。
 */

#include "bsp_led.h"

static void DelaySimple(uint32_t cycles);

int main(void)
{
    BSP_LED_Init();

    while (1)
    {
        BSP_LED_Toggle(BSP_LED_CORE);
        BSP_LED_Toggle(BSP_LED_BASE);
        DelaySimple(500000UL);
    }
}

void SystemInit(void)
{
    /* 保持复位后的 HSI 时钟，满足本章最小工程需要。 */
}

static void DelaySimple(uint32_t cycles)
{
    while (cycles > 0UL)
    {
        __asm volatile ("nop");
        --cycles;
    }
}

