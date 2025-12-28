/*
 * Copyright (c) 2006-2025, RT-Thread Development Team
 * Author: LCKFB-YZH
 */
#include <rtthread.h>
#include <rtdevice.h>
#include "bsp_ws2812.h"

// 定义句柄
TIM_HandleTypeDef htim5;
DMA_HandleTypeDef hdma_tim5_ch4_trig;

// 中断入口
void DMA1_Stream1_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&hdma_tim5_ch4_trig);
}

static void MX_DMA_Init(void)
{
    __HAL_RCC_DMA1_CLK_ENABLE();
    HAL_NVIC_SetPriority(DMA1_Stream1_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(DMA1_Stream1_IRQn);
}

static void MX_TIM5_Init(void)
{
    TIM_MasterConfigTypeDef sMasterConfig = {0};
    TIM_OC_InitTypeDef sConfigOC = {0};
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    TIM_ClockConfigTypeDef sClockSourceConfig = {0};

    __HAL_RCC_TIM5_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    // 初始化 DMA
    hdma_tim5_ch4_trig.Instance = DMA1_Stream1;
    hdma_tim5_ch4_trig.Init.Channel = DMA_CHANNEL_6;
    hdma_tim5_ch4_trig.Init.Direction = DMA_MEMORY_TO_PERIPH;
    hdma_tim5_ch4_trig.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_tim5_ch4_trig.Init.MemInc = DMA_MINC_ENABLE;
    hdma_tim5_ch4_trig.Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;
    hdma_tim5_ch4_trig.Init.MemDataAlignment = DMA_MDATAALIGN_WORD;
    hdma_tim5_ch4_trig.Init.Mode = DMA_NORMAL;
    hdma_tim5_ch4_trig.Init.Priority = DMA_PRIORITY_HIGH;
    hdma_tim5_ch4_trig.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    HAL_DMA_Init(&hdma_tim5_ch4_trig);

    // 关键：链接 DMA 到 TIM
    __HAL_LINKDMA(&htim5, hdma[TIM_DMA_ID_CC4], hdma_tim5_ch4_trig);
    __HAL_LINKDMA(&htim5,hdma[TIM_DMA_ID_TRIGGER],hdma_tim5_ch4_trig);

    htim5.Instance = TIM5;
    htim5.Init.Prescaler = 0;
    htim5.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim5.Init.Period = 105 - 1;
    htim5.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim5.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;

    if (HAL_TIM_Base_Init(&htim5) != HAL_OK)
    {
        // Error_Handler();
    }
    sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
    if (HAL_TIM_ConfigClockSource(&htim5, &sClockSourceConfig) != HAL_OK)
    {
        // Error_Handler();
    }
    if (HAL_TIM_PWM_Init(&htim5) != HAL_OK)
    {
        // Error_Handler();
    }

    sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
    sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
    HAL_TIMEx_MasterConfigSynchronization(&htim5, &sMasterConfig);

    sConfigOC.OCMode = TIM_OCMODE_PWM1;
    sConfigOC.Pulse = 0;
    sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
    sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
    HAL_TIM_PWM_ConfigChannel(&htim5, &sConfigOC, TIM_CHANNEL_4);

    GPIO_InitStruct.Pin = GPIO_PIN_3;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_PULLDOWN;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF2_TIM5;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

}

// 线程配置
#define WS2812_THREAD_STACK_SIZE    512
#define WS2812_THREAD_PRIORITY      10
#define WS2812_THREAD_TIMESLICE     10
#define WS2812_REFRESH_PERIOD_MS    1
static void ws2812_thread_entry(void *parameter)
{
    MX_DMA_Init();
    MX_TIM5_Init();
    ws2812_init();

    ws2812_set_speed(10);
    ws2812_set_effect(EFFECT_RAINBOW);

    while (1)
    {
        uint32_t now_tick = rt_tick_get();
        ws2812_run_effect(now_tick);
        rt_thread_mdelay(WS2812_REFRESH_PERIOD_MS);
    }
}

static rt_thread_t ws2812_tid = RT_NULL;

int ws2812_app_init(void)
{
    ws2812_tid = rt_thread_create("ws2812",
                                  ws2812_thread_entry,
                                  RT_NULL,
                                  WS2812_THREAD_STACK_SIZE,
                                  WS2812_THREAD_PRIORITY,
                                  WS2812_THREAD_TIMESLICE);

    if (ws2812_tid != RT_NULL) {
        rt_thread_startup(ws2812_tid);
        return 0;
    }
    return -1;
}
INIT_DEVICE_EXPORT(ws2812_app_init);

// 调试命令
static void ws2812_cmd(int argc, char** argv)
{
    if (argc < 2) {
        rt_kprintf("Usage: ws2812_test <effect_id>\n");
        return;
    }
    ws2812_set_effect(atoi(argv[1]));
}
MSH_CMD_EXPORT_ALIAS(ws2812_cmd, ws2812_test, Set ws2812 effect mode);