#include <rtthread.h>
#include <rtdevice.h>
#include <stdint.h>

#define PWM_DEVICE_NAME     "pwm10"
#define PWM_CHANNEL         1           
#define PWM_PERIOD_NS       1000000UL   /* 1kHz = 1,000,000ns */
#define STEP_COUNT          200         /* 半个呼吸周期的步数 */
#define STEP_DELAY_MS       10          /* 每步延时，呼吸速度 */
#define LED_ACTIVE_HIGH     0           /* 若 LED 低电平点亮，改为 0 反相占空比 */

#include <main.h>
TIM_HandleTypeDef htim10;

/**
  * @brief TIM10 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM10_Init(void)
{

    /* USER CODE BEGIN TIM10_Init 0 */

    /* USER CODE END TIM10_Init 0 */

    TIM_OC_InitTypeDef sConfigOC = {0};

    /* USER CODE BEGIN TIM10_Init 1 */

    /* USER CODE END TIM10_Init 1 */
    htim10.Instance = TIM10;
    htim10.Init.Prescaler = 84-1;
    htim10.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim10.Init.Period = 1000-1;
    htim10.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim10.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if (HAL_TIM_Base_Init(&htim10) != HAL_OK)
    {
        // Error_Handler();
    }
    if (HAL_TIM_PWM_Init(&htim10) != HAL_OK)
    {
        // Error_Handler();
    }
    sConfigOC.OCMode = TIM_OCMODE_PWM1;
    sConfigOC.Pulse = 0;
    sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
    sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
    if (HAL_TIM_PWM_ConfigChannel(&htim10, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
    {
        // Error_Handler();
    }
    /* USER CODE BEGIN TIM10_Init 2 */

    /* USER CODE END TIM10_Init 2 */
    HAL_TIM_MspPostInit(&htim10);

}


static void breathing_led_entry(void *parameter)
{
 rt_device_t pwm_dev = rt_device_find(PWM_DEVICE_NAME);
    if (pwm_dev == RT_NULL)
    {
        rt_kprintf("[breathe] cannot find device %s\n", PWM_DEVICE_NAME);
        return;
    }

    /* open device before use */
    if (rt_device_open(pwm_dev, RT_DEVICE_OFLAG_RDWR) != RT_EOK)
    {
        rt_kprintf("[breathe] failed to open device %s\n", PWM_DEVICE_NAME);
        return;
    }

    /* cast to PWM device pointer for PWM API calls (fixes Keil type error) */
    struct rt_device_pwm *pwm = (struct rt_device_pwm *)pwm_dev;

    /* 初始占空比为 0，先设置周期 */
    rt_pwm_set(pwm, PWM_CHANNEL, PWM_PERIOD_NS, 0);
    rt_pwm_enable(pwm, PWM_CHANNEL);

    while (1)
    {
        /* 上升 + 下降，一个完整呼吸周期 */
        for (int t = 0; t <= 2 * STEP_COUNT; t++)
        {
            /* 三角波：0..STEP_COUNT..0 */
            int b = (t <= STEP_COUNT) ? t : (2 * STEP_COUNT - t);

            /* 近似伽马：brightness ~= (b/STEP_COUNT)^2，纯整数计算 */
            uint32_t num   = (uint32_t)b * (uint32_t)b;               /* 0..(STEP_COUNT^2) */
            uint32_t denom = (uint32_t)STEP_COUNT * (uint32_t)STEP_COUNT;
            uint32_t on_ns = (uint32_t)(((uint64_t)PWM_PERIOD_NS * num) / denom);

            uint32_t pulse_ns;
            if (LED_ACTIVE_HIGH)
                pulse_ns = on_ns;                      /* 高电平点亮：占空比=亮度 */
            else
                pulse_ns = PWM_PERIOD_NS - on_ns;      /* 低电平点亮：占空比取反 */

            rt_pwm_set(pwm, PWM_CHANNEL, PWM_PERIOD_NS, pulse_ns);
            rt_thread_mdelay(STEP_DELAY_MS);
        }
    }
}

int breathing_led_init(void)
{
    MX_TIM10_Init();
    rt_thread_t tid = rt_thread_create("breathe",
                                       breathing_led_entry,
                                       RT_NULL,
                                       1024,   /* 堆栈 */
                                       15,     /* 线程优先级 */
                                       10);    /* 时间片 */
    if (tid)
    {
        rt_thread_startup(tid);
        return 0;
    }
    rt_kprintf("[breathe] create thread failed\n");
    return -1;
}
// INIT_APP_EXPORT(breathing_led_init);