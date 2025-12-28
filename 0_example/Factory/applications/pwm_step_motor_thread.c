/*
 * Copyright (c) 2024, LCKFB-YZH
 *
 * Change Logs:
 * Date           Author       Notes
 * 2024-12-06     LCKFB-YZH    Initial version, adapted to thread mode
 */

#include <rtthread.h>
#include <rtdevice.h>
#include "board.h" /* 引入 board.h 以便识别 HAL 库类型定义 */
#include <drv_gpio.h>
#ifndef RT_USING_NANO
#include <rtdevice.h>
#endif /* RT_USING_NANO */

/* ================= 宏定义配置 ================= */
#define STEP_ENCODER_DEV_NAME    "pulse1"    /* 脉冲编码器名称 */

#define PWM_DEV_NAME        "pwm2"           /* PWM设备名称 */
#define PWM_DEV_CHANNEL     1                /* PWM通道 */

#define STEP_MOTOR_DIR   GET_PIN(D, 4)
#define STEP_MOTOR_ENN   GET_PIN(D, 7)

#define MIN_SPEED_HZ        1000               /* 最小速度1kHz */
#define MAX_SPEED_HZ        5000             /* 最大速度5kHz */
#define ACCEL_STEP          50               /* 加减速步长（Hz/50ms）*/
#define CHANGE_DIR_PAUSE    10               /* 方向切换前暂停时间(ms) */

#define THREAD_PRIORITY     25               /* 线程优先级 */
#define THREAD_STACK_SIZE   1024             /* 线程栈大小 */
#define THREAD_TIMESLICE    10               /* 时间片 */

/* ================= 全局变量管理 ================= */
static rt_thread_t motor_tid = RT_NULL;      /* 电机控制线程句柄 */
static struct rt_device_pwm *pwm_dev;        /* PWM设备句柄 */
TIM_HandleTypeDef htim2;                     /* 直接操作HAL库句柄（如果必须） */
static rt_bool_t motor_running = RT_FALSE;   /* 电机运行状态标志 */

/* ================= 硬件底层初始化 (HAL层) ================= */
/* 
 * 注意：在标准的RT-Thread工程中，底层定时器初始化通常位于 drv_pwm.c 中。
 * 这里的 HAL_TIM_PWM_Init 代码可能是为了配置特殊的定时器模式而保留的。
 * 如果仅使用标准 PWM 功能，建议依赖 RT-Thread 的 PWM 框架，移除这部分 HAL 调用。
 */
static void MX_TIM2_Init_User(void)
{
    TIM_MasterConfigTypeDef sMasterConfig = {0};
    TIM_OC_InitTypeDef sConfigOC = {0};

    htim2.Instance = TIM2;
    htim2.Init.Prescaler = 84 - 1;
    htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim2.Init.Period = 500;
    htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    
    if (HAL_TIM_PWM_Init(&htim2) != HAL_OK)
    {
        rt_kprintf("HAL_TIM_PWM_Init Error\n");
    }
    
    sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
    sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
    if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
    {
        rt_kprintf("HAL_TIMEx_MasterConfigSynchronization Error\n");
    }
    
    sConfigOC.OCMode = TIM_OCMODE_PWM1;
    sConfigOC.Pulse = 0;
    sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
    sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
    if (HAL_TIM_PWM_ConfigChannel(&htim2, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
    {
        rt_kprintf("HAL_TIM_PWM_ConfigChannel Error\n");
    }
}

/* ================= 线程入口函数 ================= */
static void motor_thread_entry(void *parameter)
{
    rt_uint32_t current_speed_hz = MIN_SPEED_HZ;
    rt_uint64_t period, pulse;
    rt_uint32_t dir = 1;            /* 速度增减方向标志: 1加速, 0减速 */
    rt_uint32_t motor_dir = 0;      /* 电机物理转向标志 */
    rt_err_t ret = RT_EOK;
    rt_device_t step_pulse_encoder_dev = RT_NULL;
    rt_int32_t count1;

    /* 初始化引脚 */
    rt_pin_mode(STEP_MOTOR_DIR, PIN_MODE_OUTPUT);
    rt_pin_mode(STEP_MOTOR_ENN, PIN_MODE_OUTPUT);

    /* 1. 查找编码器设备 */
    step_pulse_encoder_dev = rt_device_find(STEP_ENCODER_DEV_NAME);
    if (step_pulse_encoder_dev == RT_NULL)
    {
        rt_kprintf("Error: Cannot find pulse encoder device %s\n", STEP_ENCODER_DEV_NAME);
        goto __exit;
    }

    ret = rt_device_open(step_pulse_encoder_dev, RT_DEVICE_OFLAG_RDONLY);
    if (ret != RT_EOK)
    {
        rt_kprintf("open %s device failed!\n", STEP_ENCODER_DEV_NAME);
        goto __exit;
    }

    /* 2. 初始化自定义的 HAL 定时器配置 (保留用户原有逻辑) */
    MX_TIM2_Init_User();

    /* 3. 初始化 GPIO */
    rt_pin_mode(STEP_MOTOR_DIR, PIN_MODE_OUTPUT);
    rt_pin_mode(STEP_MOTOR_ENN, PIN_MODE_OUTPUT);
    rt_pin_write(STEP_MOTOR_ENN, PIN_LOW);   /* 使能电机 */
    rt_pin_write(STEP_MOTOR_DIR, PIN_HIGH);  /* 初始方向 */

    /* 4. 查找 PWM 设备 */
    pwm_dev = (struct rt_device_pwm *)rt_device_find(PWM_DEV_NAME);
    if (pwm_dev == RT_NULL) {
        rt_kprintf("Error: Cannot find PWM device %s\n", PWM_DEV_NAME);
        goto __exit;
    }

    /* 5. 启动初始 PWM */
    period = 1000000000UL / current_speed_hz;
    pulse = period / 2;
    rt_pwm_set(pwm_dev, PWM_DEV_CHANNEL, period, pulse);
    rt_pwm_enable(pwm_dev, PWM_DEV_CHANNEL);

    rt_kprintf(" Motor Control Thread Started.\n");

    /* 6. 循环控制逻辑 */
    while (motor_running)
    {
        /* --- 速度规划逻辑 --- */
        if (dir) {
            current_speed_hz += ACCEL_STEP;
        } else {
            current_speed_hz -= ACCEL_STEP;
        }

        if (current_speed_hz >= MAX_SPEED_HZ) {
            current_speed_hz = MAX_SPEED_HZ;
            dir = 0; /* 达到最高速，开始减速 */
        } else if (current_speed_hz <= MIN_SPEED_HZ) {
            current_speed_hz = MIN_SPEED_HZ;
            dir = 1; /* 达到最低速，开始加速 */
        }

        /* --- PWM 参数计算 --- */
        if (current_speed_hz > 0) {
            period = 1000000000UL / current_speed_hz;
            period = period ? period : 1;
        } else {
            period = 1000000000UL / MIN_SPEED_HZ;
        }
        pulse = period / 2;

        /* --- 硬件更新 --- */
        rt_pwm_set(pwm_dev, PWM_DEV_CHANNEL, period, pulse);

        /* --- 换向逻辑 --- */
        if (current_speed_hz == MIN_SPEED_HZ && dir == 1) {
            /* 速度降到最低准备加速时，执行换向 */
            rt_pwm_disable(pwm_dev, PWM_DEV_CHANNEL);
            rt_thread_mdelay(CHANGE_DIR_PAUSE);

            motor_dir = !motor_dir;
            rt_pin_write(STEP_MOTOR_DIR, motor_dir ? PIN_HIGH : PIN_LOW);

            rt_thread_mdelay(10);
            rt_pwm_enable(pwm_dev, PWM_DEV_CHANNEL);
        }

        /* 读取编码器 (可选) */
        rt_device_read(step_pulse_encoder_dev, 0, &count1, 1);

        /* 调试信息 */
        // rt_kprintf("Speed: %4u Hz | Direction: %s | encoder_count:%d\n",
        //            current_speed_hz,
        //            motor_dir ? "FWD" : "REV",count1);

        /* 周期延时 */
        rt_thread_mdelay(50);
    }

__exit:
    /* 退出前的清理工作 */
    if (pwm_dev) {
        rt_pwm_disable(pwm_dev, PWM_DEV_CHANNEL);
    }
    /* 可以在这里关闭 step_pulse_encoder_dev，视需求而定 */
    
    rt_kprintf("Motor Control Thread Stopped.\n");
    motor_tid = RT_NULL; /* 清空句柄，允许再次创建 */
}


/* ================= 命令行接口 (MSH) ================= */

/* 启动命令 */
static int pwm_step_motor_start(int argc, char *argv[])
{
    if (motor_tid != RT_NULL)
    {
        rt_kprintf("Error: Motor thread is already running!\n");
        return RT_ERROR;
    }

    motor_running = RT_TRUE;

    /* 动态创建线程 */
    motor_tid = rt_thread_create("motor_th",
                                 motor_thread_entry,
                                 RT_NULL,
                                 THREAD_STACK_SIZE,
                                 THREAD_PRIORITY,
                                 THREAD_TIMESLICE);

    if (motor_tid != RT_NULL)
    {
        rt_thread_startup(motor_tid);
        rt_kprintf("Motor thread created successfully.\n");
    }
    else
    {
        rt_kprintf("Error: Failed to create motor thread.\n");
        return RT_ERROR;
    }

    return RT_EOK;
}
INIT_APP_EXPORT(pwm_step_motor_start);
/* 导出命令: motor_start */
MSH_CMD_EXPORT_ALIAS(pwm_step_motor_start, step_motor_start, Start step motor sample);

/* 停止命令 */
static int pwm_step_motor_stop(int argc, char *argv[])
{
    if (motor_tid == RT_NULL)
    {
        rt_kprintf("Warning: Motor thread is not running.\n");
        return RT_EOK;
    }

    rt_kprintf("Stopping motor thread...\n");
    motor_running = RT_FALSE; /* 这是一个标志位，线程会在下一次循环判断时退出 */

    /* 
     * 这里不需要 rt_thread_delete，因为线程函数执行完毕后会自动删除自身。
     * 我们只需要等待它自己退出即可。
     */
    
    return RT_EOK;
}
/* 导出命令: motor_stop */
MSH_CMD_EXPORT_ALIAS(pwm_step_motor_stop, step_motor_stop, Stop step motor sample);
