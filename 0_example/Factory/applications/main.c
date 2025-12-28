/*
 * Copyright (c) 2023, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-07-06     Supperthomas first version
 * 2023-12-03     Meco Man     support nano version
 * 2024-04-13     yuanzihao    adaptation for SkyStar STM32F407 version
 */

#include <board.h>
#include <rtthread.h>
#include <drv_gpio.h>
#ifndef RT_USING_NANO
#include <rtdevice.h>
#endif /* RT_USING_NANO */

#include <stdio.h>

#include <beep.h>

#include "st7789.h"
#include "foundation_study_switch.h"

#define GPIO_LED    GET_PIN(B, 2)


#define DC_MOTOR1_IN1  GET_PIN(E, 5)
#define DC_MOTOR1_IN2   GET_PIN(E, 6)
#define DC_MOTOR2_IN1  GET_PIN(B, 14)
#define DC_MOTOR2_IN2   GET_PIN(B, 15)

#define BUZZER_ACTIVE_PIN GET_PIN(A, 6)
#define RELAY_ACTIVE_PIN GET_PIN(A, 4)

#define DCM1OTOR_PWM_DEV_NAME        "pwm9"  /* PWM设备名称 */
#define DC1_PWM_DEV_CHANNEL_1     1       /* PWM通道 */
#define DC1_PWM_DEV_CHANNEL_2     2       /* PWM通道 */

#define DCM2OTOR_PWM_DEV_NAME        "pwm12"  /* PWM设备名称 */
#define DC2_PWM_DEV_CHANNEL_1     1       /* PWM通道 */
#define DC2_PWM_DEV_CHANNEL_2     2       /* PWM通道 */

#define BEEP_PWM_DEV_NAME        "pwm13"  /* PWM设备名称 */
#define BEEP_PWM_DEV_CHANNEL_1     1       /* PWM通道 */

extern void HAL_TIM_MspPostInit(TIM_HandleTypeDef* htim);
extern int rs485_send_data(char *tbuf, rt_uint16_t t_len);

TIM_HandleTypeDef htim9;
TIM_HandleTypeDef htim12;
TIM_HandleTypeDef htim13;

struct rt_device_pwm *pwm9_dev;      /* PWM设备句柄 */
struct rt_device_pwm *pwm12_dev;      /* PWM设备句柄 */

uint8_t is_wav_play_test = 0;

extern int wav_play(const char *filename, int volume);

static uint8_t lckfb_rs485_test[]="lckfb_rs485_test";

int main(void)
{

    rt_pin_mode(GPIO_LED, PIN_MODE_OUTPUT);
    rt_pin_mode(RELAY_ACTIVE_PIN, PIN_MODE_OUTPUT);
    //开启继电器
    rt_pin_write(BUZZER_ACTIVE_PIN, PIN_LOW);

    // rt_pin_mode(DC_MOTOR1_IN1, PIN_MODE_OUTPUT);
    // rt_pin_mode(DC_MOTOR1_IN2, PIN_MODE_OUTPUT);
    //
    // rt_pin_write(DC_MOTOR1_IN1, PIN_HIGH);
    // rt_pin_write(DC_MOTOR1_IN2, PIN_HIGH);

    rt_kprintf("clion download test!\r\n");


    TIM_OC_InitTypeDef sConfigOC = {0};

    rt_uint64_t period, pulse;

    htim9.Instance = TIM9;
    htim9.Init.Prescaler = 84-1;
    htim9.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim9.Init.Period = 500;
    htim9.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim9.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    if (HAL_TIM_PWM_Init(&htim9) != HAL_OK)
    {

    }
    sConfigOC.OCMode = TIM_OCMODE_PWM1;
    sConfigOC.Pulse = 0;
    sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
    sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
    if (HAL_TIM_PWM_ConfigChannel(&htim9, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
    {

    }
    if (HAL_TIM_PWM_ConfigChannel(&htim9, &sConfigOC, TIM_CHANNEL_2) != HAL_OK)
    {

    }

    htim12.Instance = TIM12;
    htim12.Init.Prescaler = 42-1;
    htim12.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim12.Init.Period = 500;
    htim12.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim12.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    if (HAL_TIM_PWM_Init(&htim12) != HAL_OK)
    {

    }
    sConfigOC.OCMode = TIM_OCMODE_PWM1;
    sConfigOC.Pulse = 0;
    sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
    sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
    if (HAL_TIM_PWM_ConfigChannel(&htim12, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
    {

    }
    if (HAL_TIM_PWM_ConfigChannel(&htim12, &sConfigOC, TIM_CHANNEL_2) != HAL_OK)
    {

    }

    /* 查找PWM设备 */
    pwm9_dev = (struct rt_device_pwm *)rt_device_find(DCM1OTOR_PWM_DEV_NAME);
    if (pwm9_dev == RT_NULL) {
        rt_kprintf("Error: Cannot find PWM device %s\n", DCM1OTOR_PWM_DEV_NAME);
        return RT_ERROR;
    }
    /* 查找PWM设备 */
    pwm12_dev = (struct rt_device_pwm *)rt_device_find(DCM2OTOR_PWM_DEV_NAME);
    if (pwm9_dev == RT_NULL) {
        rt_kprintf("Error: Cannot find PWM device %s\n", DCM2OTOR_PWM_DEV_NAME);
        return RT_ERROR;
    }



    period = 1000000000UL / 1000; /* 1秒=1e9纳秒 */
    pulse = period * 0.8;  /* 50%占空比 */

    // rt_pwm_set(pwm9_dev, DC1_PWM_DEV_CHANNEL_1, period, pulse);
    // rt_pwm_enable(pwm9_dev, DC1_PWM_DEV_CHANNEL_1);

    rt_pwm_set(pwm9_dev, DC1_PWM_DEV_CHANNEL_2, period, pulse);
    rt_pwm_enable(pwm9_dev, DC1_PWM_DEV_CHANNEL_2);

    // rt_pwm_set(pwm12_dev, DC2_PWM_DEV_CHANNEL_1, period, pulse);
    // rt_pwm_enable(pwm12_dev, DC2_PWM_DEV_CHANNEL_1);

    rt_pwm_set(pwm12_dev, DC2_PWM_DEV_CHANNEL_2, period, pulse);
    rt_pwm_enable(pwm12_dev, DC2_PWM_DEV_CHANNEL_2);


    htim13.Instance = TIM13;
    htim13.Init.Prescaler = 42-1;
    htim13.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim13.Init.Period = 500;
    htim13.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim13.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    if (HAL_TIM_PWM_Init(&htim13) != HAL_OK)
    {

    }
    sConfigOC.OCMode = TIM_OCMODE_PWM1;
    sConfigOC.Pulse = 0;
    sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
    sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
    if (HAL_TIM_PWM_ConfigChannel(&htim13, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
    {

    }

    foundation_study_resource_switch(FS_BUZZER_PASSIVE);
    rt_thread_mdelay(10);
    beep_init(GET_PIN(A, 6), PIN_HIGH);
    beep(1, 50, 50, 2700); //2.7kHz
    rt_thread_mdelay(300);

    rt_pin_mode(BUZZER_ACTIVE_PIN, PIN_MODE_OUTPUT);
    foundation_study_resource_switch(FS_BUZZER_ACTIVE);
    rt_pin_write(BUZZER_ACTIVE_PIN, PIN_HIGH);
    rt_thread_mdelay(50);
    rt_pin_write(BUZZER_ACTIVE_PIN, PIN_LOW);

    //关闭继电器
    rt_pin_write(RELAY_ACTIVE_PIN, PIN_HIGH);

    foundation_study_resource_switch(FS_DC_MOTOR_ENABLE);


    // if (st7789_init("spi1") == RT_EOK)
    // {
    //     rt_kprintf("ST7789 Init Success!\n");
    //
    //     st7789_demo();
    //
    // }
    // else
    // {
    //     rt_kprintf("ST7789 Init Failed!\n");77


    while (1)
    {
        rt_pin_write(GPIO_LED, PIN_HIGH);
        rt_thread_mdelay(300);

        rt_pin_write(GPIO_LED, PIN_LOW);
        rt_thread_mdelay(700);

        rs485_send_data(lckfb_rs485_test,sizeof(lckfb_rs485_test)/sizeof(lckfb_rs485_test[0]));

        if (is_wav_play_test == 1)
        {
            is_wav_play_test = 0;
            rt_thread_mdelay(100);
            wav_play("/sdcard/251213.wav",80);
            rt_thread_mdelay(100000);
        }

        // rt_thread_mdelay(2000);
        // rt_pwm_disable(pwm9_dev, DC1_PWM_DEV_CHANNEL_1);
        // rt_pwm_disable(pwm12_dev, DC2_PWM_DEV_CHANNEL_1);
        // rt_pwm_set(pwm9_dev, DC1_PWM_DEV_CHANNEL_2, period, pulse);
        // rt_pwm_enable(pwm9_dev, DC1_PWM_DEV_CHANNEL_2);
        // rt_pwm_set(pwm12_dev, DC2_PWM_DEV_CHANNEL_2, period, pulse);
        // rt_pwm_enable(pwm12_dev, DC2_PWM_DEV_CHANNEL_2);
        //
        // rt_thread_mdelay(3000);
        // rt_pwm_disable(pwm9_dev, DC1_PWM_DEV_CHANNEL_2);
        // rt_pwm_disable(pwm12_dev, DC2_PWM_DEV_CHANNEL_2);
        // rt_pwm_set(pwm9_dev, DC1_PWM_DEV_CHANNEL_1, period, pulse);
        // rt_pwm_enable(pwm9_dev, DC1_PWM_DEV_CHANNEL_1);
        // rt_pwm_set(pwm12_dev, DC2_PWM_DEV_CHANNEL_1, period, pulse);
        // rt_pwm_enable(pwm12_dev, DC2_PWM_DEV_CHANNEL_1);

    }
}



/*
 * 程序清单：这是一个脉冲编码器设备使用例程
 * 例程导出了 pulse_encoder_sample 命令到控制终端
 * 命令调用格式：pulse_encoder_sample
 * 程序功能：每隔 500 ms 读取一次脉冲编码器外设的计数值，然后清空计数值，将读取到的计数值打印出来。
*/

#include <rtthread.h>
#include <rtdevice.h>

#define PULSE_ENCODER_DEV_NAME1    "pulse1"    /* 脉冲编码器名称 */
#define PULSE_ENCODER_DEV_NAME3    "pulse3"    /* 脉冲编码器名称 */
#define PULSE_ENCODER_DEV_NAME4    "pulse4"    /* 脉冲编码器名称 */

static int pulse_encoder_sample(int argc, char *argv[])
{
    rt_err_t ret = RT_EOK;
    rt_device_t pulse_encoder_dev1 = RT_NULL;   /* 脉冲编码器设备句柄 */
    rt_device_t pulse_encoder_dev3 = RT_NULL;   /* 脉冲编码器设备句柄 */
    rt_device_t pulse_encoder_dev4 = RT_NULL;   /* 脉冲编码器设备句柄 */
    rt_uint32_t index;
    rt_int32_t count1;
    rt_int32_t count3;
    rt_int32_t count4;


    /* 查找脉冲编码器设备 */
    pulse_encoder_dev1 = rt_device_find(PULSE_ENCODER_DEV_NAME1);
    pulse_encoder_dev3 = rt_device_find(PULSE_ENCODER_DEV_NAME3);
    pulse_encoder_dev4 = rt_device_find(PULSE_ENCODER_DEV_NAME4);
    if (pulse_encoder_dev1 == RT_NULL)
    {
        rt_kprintf("pulse encoder sample run failed! can't find %s device!\n", PULSE_ENCODER_DEV_NAME1);
        return RT_ERROR;
    }

    if (pulse_encoder_dev3 == RT_NULL)
    {
        rt_kprintf("pulse encoder sample run failed! can't find %s device!\n", PULSE_ENCODER_DEV_NAME1);
        return RT_ERROR;
    }
    if (pulse_encoder_dev4 == RT_NULL)
    {
        rt_kprintf("pulse encoder sample run failed! can't find %s device!\n", PULSE_ENCODER_DEV_NAME1);
        return RT_ERROR;
    }

    /* 以只读方式打开设备 */
    ret = rt_device_open(pulse_encoder_dev1, RT_DEVICE_OFLAG_RDONLY);
    if (ret != RT_EOK)
    {
        rt_kprintf("open %s device failed!\n", PULSE_ENCODER_DEV_NAME1);
        return ret;
    }
    ret = rt_device_open(pulse_encoder_dev3, RT_DEVICE_OFLAG_RDONLY);
    if (ret != RT_EOK)
    {
        rt_kprintf("open %s device failed!\n", PULSE_ENCODER_DEV_NAME3);
        return ret;
    }
    ret = rt_device_open(pulse_encoder_dev4, RT_DEVICE_OFLAG_RDONLY);
    if (ret != RT_EOK)
    {
        rt_kprintf("open %s device failed!\n", PULSE_ENCODER_DEV_NAME4);
        return ret;
    }

    for (index = 0; index <= 1000; index ++)
    {
        rt_thread_mdelay(50);
        /* 读取脉冲编码器计数值 */
        rt_device_read(pulse_encoder_dev1, 0, &count1, 1);
        rt_device_read(pulse_encoder_dev3, 0, &count3, 1);
        rt_device_read(pulse_encoder_dev4, 0, &count4, 1);
        /* 清空脉冲编码器计数值 */
        // rt_device_control(pulse_encoder_dev, PULSE_ENCODER_CMD_CLEAR_COUNT, RT_NULL);
        rt_kprintf("encoder1:%d,encoder3:%d,encoder4:%d\n",count1,count3,count4);
    }

    rt_device_close(pulse_encoder_dev1);
    rt_device_close(pulse_encoder_dev3);
    rt_device_close(pulse_encoder_dev4);
    return ret;
}
/* 导出到 msh 命令列表中 */
MSH_CMD_EXPORT(pulse_encoder_sample, pulse encoder sample);

/*
 * RT-Thread 5.1.0 SPI 主机示例（无需控制台命令，开机自动运行）
 * 作用：作为 SPI 主机读取你前面实现的 STM32F407 SPI 从机的“实时递增字节”
 *
 * 特点
 * - 上电自动：绑定一个 GPIO 作为片选，配置 SPI 参数（8bit, Mode 0, MSB, 1MHz），并循环读取
 * - 每 10ms 读取 1 字节并通过 rt_kprintf 打印
 * - 每 1s 读取一帧 32 字节作为示例
 *
 * 使用前请确认
 * - 已在 menuconfig 启用 RT_USING_SPI 和对应 BSP 的 SPI 驱动
 * - 物理连线（主机 → 从机）：
 *   SCK → PB10, MOSI → PC3, MISO ← PC2, CS → PD11（低有效），共地
 * - 根据你的“主机板”硬件修改下面宏：SPI_BUS_NAME、SPI_CS_PORT、SPI_CS_PIN
 *
 * 说明
 * - 对于 STM32 的 RT-Thread BSP，SPI 总线名通常为 "spi1"/"spi2"/...，可在 list_device 或驱动文档查看
 * - 片选使用 rt_hw_spi_device_attach 绑定一个 GPIO 脚；之后每次传输驱动会自动拉低/拉高片选
 */

#include <rtthread.h>
#include <rtdevice.h>
#include <string.h>
#include <stdlib.h>

#if !defined(RT_USING_SPI)
# error "Please enable RT_USING_SPI in menuconfig."
#endif

/* ===================== 根据你的主机板硬件修改这里 ===================== */
#define SPI_BUS_NAME     "spi2"       /* 主机板上的 SPI 总线名（例如 "spi1", "spi2"） */
#define SPI_DEV_NAME     "spislave"   /* 绑定出的 SPI 设备名（自定义） */
#define SPI_SPEED_HZ     (1000000UL)  /* 主机时钟：1 MHz，先低速验证再提高 */
#define DUMMY_TX_BYTE    0x55         /* 主机发送的占位字节（用于产生时钟） */


/* STM32 平台使用 HAL GPIO 定义作为片选口线（主机侧 GPIO 对应到从机 PD11） */
#include "drv_spi.h"
#include "stm32f4xx_hal.h"
/* 修改为你主机板实际连到从机 PD11 的那个 GPIO 引脚 */
#ifndef SPI_CS_PORT
#define SPI_CS_PORT      GPIOD
#endif
#ifndef SPI_CS_PIN
#define SPI_CS_PIN       GPIO_PIN_11
#endif

/* ==================================================================== */

static struct rt_spi_device *s_spi = RT_NULL;

static int spi_master_setup(void)
{
    rt_err_t err;

    /* 先绑定片选，生成一个 SPI 设备 */
    err = rt_hw_spi_device_attach(SPI_BUS_NAME, SPI_DEV_NAME, GET_PIN(D, 11));
    if (err != RT_EOK)
    {
        rt_kprintf("[spi-demo] attach failed: %d (bus=%s)\n", (int)err, SPI_BUS_NAME);
        return -1;
    }

    s_spi = (struct rt_spi_device *)rt_device_find(SPI_DEV_NAME);
    if (!s_spi)
    {
        rt_kprintf("[spi-demo] device '%s' not found\n", SPI_DEV_NAME);
        return -2;
    }

    /* 配置：8bit、Mode0、MSB、指定速率 */
    struct rt_spi_configuration cfg;
    cfg.data_width = 8;
    cfg.mode       = RT_SPI_MASTER | RT_SPI_MODE_0 | RT_SPI_MSB;
    cfg.max_hz     = SPI_SPEED_HZ;

    err = rt_spi_configure(s_spi, &cfg);
    if (err != RT_EOK)
    {
        rt_kprintf("[spi-demo] configure failed: %d\n", (int)err);
        return -3;
    }

    rt_kprintf("[spi-demo] ready. bus=%s dev=%s cs=%p/%04X speed=%lu Hz\n",
               SPI_BUS_NAME, SPI_DEV_NAME, (void*)SPI_CS_PORT, (unsigned)SPI_CS_PIN, (unsigned long)SPI_SPEED_HZ);
    return 0;
}

static void spi_reader_thread(void *parameter)
{
    /* 等待系统与从机就绪（例如对端上电初始化） */
    rt_thread_mdelay(2000);

    if (spi_master_setup() != 0)
    {
        rt_kprintf("[spi-demo] init failed, exit.\n");
        return;
    }

    rt_uint8_t tx = DUMMY_TX_BYTE;
    rt_uint8_t rx = 0;

    /* 周期性单字节读取：每 10ms 读 1 字节（方便观察从机 1ms 递增） */
    rt_uint32_t tick = 0;
    while (1)
    {
        (void)rt_spi_transfer(s_spi, &tx, &rx, 1);
        rt_kprintf("[spi-demo] rx=0x%02X (%3u)\n", rx, rx);

        /* 每 100 次（大约 1 秒）演示 burst 读一帧 32 字节 */
        if ((++tick % 100) == 0)
        {
            enum { BURST_LEN = 32 };
            rt_uint8_t tbuf[BURST_LEN];
            rt_uint8_t rbuf[BURST_LEN];
            memset(tbuf, DUMMY_TX_BYTE, sizeof(tbuf));
            memset(rbuf, 0x00, sizeof(rbuf));

            rt_size_t n = rt_spi_transfer(s_spi, tbuf, rbuf, BURST_LEN);
            rt_kprintf("[spi-demo] burst %d bytes:\n", (int)n);
            for (int i = 0; i < (int)n; i++)
            {
                if ((i % 16) == 0) rt_kprintf("  %03d: ", i);
                rt_kprintf("%02X ", rbuf[i]);
                if ((i % 16) == 15 || i == (int)n - 1) rt_kprintf("\n");
            }
        }

        rt_thread_mdelay(100);
    }
}

int start_spi_master_demo(void)
{
    rt_thread_t th = rt_thread_create("spi_rd",
                                      spi_reader_thread,
                                      RT_NULL,
                                      2048,     /* 栈 */
                                      20,       /* 优先级（适中） */
                                      10);      /* 时间片 */
    if (th)
    {
        rt_thread_startup(th);
        return 0;
    }
    rt_kprintf("[spi-demo] create thread failed\n");
    return -1;
}
// INIT_APP_EXPORT(start_spi_master_demo);

#include "x9555.h"

x9555_device_t my_x9555_input_dev;

static void x9555_input_thread(void *parameter)
{
    rt_bool_t pin_level0_0;
    rt_bool_t pin_level0_1;
    rt_bool_t pin_level0_2;
    rt_bool_t pin_level0_3;
    rt_bool_t pin_level0_4;
    rt_bool_t pin_level0_5;
    rt_bool_t pin_level0_6;
    rt_bool_t pin_level0_7;

    rt_bool_t pin_level1_0;
    rt_bool_t pin_level1_1;
    rt_bool_t pin_level1_2;
    rt_bool_t pin_level1_3;
    rt_bool_t pin_level1_4;
    rt_bool_t pin_level1_5;
    rt_bool_t pin_level1_6;
    rt_bool_t pin_level1_7;

    my_x9555_input_dev = x9555_init("RT_NULL", "i2c1", 0x20);
    if (my_x9555_input_dev == RT_NULL)
    {
        rt_kprintf("x9555 device init failed.\n");
    }

    x9555_port_mode(my_x9555_input_dev, X9555_PORT_0, X9555_INPUT);
    x9555_port_mode(my_x9555_input_dev, X9555_PORT_1, X9555_INPUT);


    while (1)
    {

        // 读取管脚 IO 1.7 的电平
        pin_level0_0 = x9555_pin_read(my_x9555_input_dev, X9555_IO_0_0, X9555_INPUT);
        pin_level0_1 = x9555_pin_read(my_x9555_input_dev, X9555_IO_0_1, X9555_INPUT);
        pin_level0_2 = x9555_pin_read(my_x9555_input_dev, X9555_IO_0_2, X9555_INPUT);
        pin_level0_3 = x9555_pin_read(my_x9555_input_dev, X9555_IO_0_3, X9555_INPUT);
        pin_level0_4 = x9555_pin_read(my_x9555_input_dev, X9555_IO_0_4, X9555_INPUT);
        pin_level0_5 = x9555_pin_read(my_x9555_input_dev, X9555_IO_0_5, X9555_INPUT);
        pin_level0_6 = x9555_pin_read(my_x9555_input_dev, X9555_IO_0_6, X9555_INPUT);
        pin_level0_7 = x9555_pin_read(my_x9555_input_dev, X9555_IO_0_7, X9555_INPUT);


        pin_level1_0 = x9555_pin_read(my_x9555_input_dev, X9555_IO_1_0, X9555_INPUT);
        pin_level1_1 = x9555_pin_read(my_x9555_input_dev, X9555_IO_1_1, X9555_INPUT);
        pin_level1_2 = x9555_pin_read(my_x9555_input_dev, X9555_IO_1_2, X9555_INPUT);
        pin_level1_3 = x9555_pin_read(my_x9555_input_dev, X9555_IO_1_3, X9555_INPUT);
        pin_level1_4 = x9555_pin_read(my_x9555_input_dev, X9555_IO_1_4, X9555_INPUT);
        pin_level1_5 = x9555_pin_read(my_x9555_input_dev, X9555_IO_1_5, X9555_INPUT);
        pin_level1_6 = x9555_pin_read(my_x9555_input_dev, X9555_IO_1_6, X9555_INPUT);
        pin_level1_7 = x9555_pin_read(my_x9555_input_dev, X9555_IO_1_7, X9555_INPUT);


        rt_kprintf("x9555 pin read: 0_0=%d, 0_1=%d, 0_2=%d, 0_3=%d, 0_4=%d, 0_5=%d, 0_6=%d, 0_7=%d, \n",
                    pin_level0_0,
                    pin_level0_1,
                    pin_level0_2,
                    pin_level0_3,
                    pin_level0_4,
                    pin_level0_5,
                    pin_level0_6,
                    pin_level0_7
                    );
        rt_kprintf("x9555 pin read: 1_0=%d, 1_1=%d, 1_2=%d, 1_3=%d, 1_4=%d, 1_5=%d, 1_6=%d, 1_7=%d, \n",
                    pin_level1_0,
                    pin_level1_1,
                    pin_level1_2,
                    pin_level1_3,
                    pin_level1_4,
                    pin_level1_5,
                    pin_level1_6,
                    pin_level1_7
                    );

        rt_thread_mdelay(100);
    }
}


int start_x9555_input_demo(void)
{
    rt_thread_t th = rt_thread_create("x9555",
                                      x9555_input_thread,
                                      RT_NULL,
                                      2048,     /* 栈 */
                                      20,       /* 优先级（适中） */
                                      10);      /* 时间片 */
    if (th)
    {
        rt_thread_startup(th);
        return 0;
    }
    rt_kprintf("x9555_input_thread create thread failed\n");
    return -1;
}
/* 导出到 msh 命令列表中 */
MSH_CMD_EXPORT(start_x9555_input_demo, start_x9555_input_demo);

x9555_device_t my_x9555_output_dev;

static void x9555_output_thread(void *parameter)
{

    my_x9555_output_dev = x9555_init("RT_NULL", "i2c1", 0x20);
    if (my_x9555_output_dev == RT_NULL)
    {
        rt_kprintf("x9555 device init failed.\n");
    }

    int i;
    // 定义一个数组，存储流水灯的每一步状态
    rt_uint8_t patterns[] = {
        0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, // 从左到右
        0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01        // 从右到左 (不含两端)
    };
    // 计算数组元素个数
    int pattern_count = sizeof(patterns) / sizeof(patterns[0]);

    // x9555_port_mode(my_x9555_output_dev, X9555_PORT_0, X9555_OUTPUT);
    x9555_port_mode(my_x9555_output_dev, X9555_PORT_1, X9555_OUTPUT);


    while (1)
    {

        // x9555_port_write(my_x9555_output_dev, X9555_PORT_0, 0xFF);
        x9555_port_write(my_x9555_output_dev, X9555_PORT_1, 0xFF);

        rt_thread_mdelay(500);

        // x9555_port_write(my_x9555_output_dev, X9555_PORT_0, 0x00);
        x9555_port_write(my_x9555_output_dev, X9555_PORT_1, 0x00);

        rt_thread_mdelay(500);

        // x9555_port_write(my_x9555_output_dev, X9555_PORT_0, 0xFF);

        // 在 PORT_0 闪烁的一个周期内，让 PORT_1 完成一次完整的流水灯扫描
        for (i = 0; i < pattern_count; i++)
        {
            // PORT_1 实现流水灯
            x9555_port_write(my_x9555_output_dev, X9555_PORT_1, ~patterns[i]);
            rt_thread_mdelay(125); // 流水灯移动速度
        }

    }
}


int start_x9555_output_demo(void)
{
    rt_thread_t th = rt_thread_create("x9555",
                                      x9555_output_thread,
                                      RT_NULL,
                                      512,     /* 栈 */
                                      20,       /* 优先级（适中） */
                                      10);      /* 时间片 */
    if (th)
    {
        rt_thread_startup(th);
        return 0;
    }
    rt_kprintf("x9555_output_thread create thread failed\n");
    return -1;
}
INIT_APP_EXPORT(start_x9555_output_demo);
/* 导出到 msh 命令列表中 */
// MSH_CMD_EXPORT(start_x9555_output_demo, start_x9555_output_demo);



#include <rtthread.h>
#include <rtdevice.h>
#include <sys/signal.h>

#define ADC_DEV_NAME        "adc1"      /* ADC 设备名称 */
static rt_thread_t adc_thread = RT_NULL;

/* 要读取的ADC通道数组 */
static const rt_uint8_t ADC_CHANNELS[] = {8, 9, 10};

/*
 * 滤波系数设置 (0~SHIFT_MAX)
 * 系数越大，滤波效果越强（波形越平滑），但对突变信号的跟随越慢。
 * 系数越小，跟随越快，但抗干扰能力越弱。
 * 建议值：2~5 对应 2^2=4 到 2^5=32 倍的加权
 */
#define FILTER_SHIFT    3   // 相当于 1/8 的新值权重，7/8 的历史值权重

/* 根据实际通道数量修改此处 */
#define ADC_CH_NUM      3   // 有3个通道

/*
 * 历史值记录数组
 * static 变量会自动初始化为0，存放上一次滤波后的值
 */
static rt_uint32_t s_adc_history[ADC_CH_NUM] = {0};
static rt_bool_t   s_is_first_run[ADC_CH_NUM] = {RT_TRUE, RT_TRUE, RT_TRUE}; // 标记是否是第一次运行

/*
 * 高性能一阶滞后滤波函数
 * index: 通道在数组中的索引 (0 ~ ADC_CH_NUM-1)
 * new_value: 当前ADC采样的原始值
 */
static rt_uint32_t adc_filter_calc(rt_uint8_t index, rt_uint32_t new_value)
{
    /* 安全检查，防止数组越界 */
    if(index >= ADC_CH_NUM) return new_value;

    /*
     * 第一次运行时，直接将当前值作为历史值。
     * 否则，滤波值会从0慢慢爬升到真实电压，导致刚上电时数据偏小。
     */
    if(s_is_first_run[index] == RT_TRUE)
    {
        s_adc_history[index] = new_value;
        s_is_first_run[index] = RT_FALSE;
        return new_value;
    }

    /*
     * 核心算法：
     * Y(n) = ( Y(n-1) * (2^k - 1) + X(n) ) / 2^k
     * 使用位移运算代替乘除法，极大提升CPU效率
     */
    rt_uint32_t history = s_adc_history[index];

    /* 计算公式：((历史值 << shift) - 历史值 + 当前值) >> shift */
    /* 等价于：(历史值 * 7 + 当前值) / 8  (当 shift=3 时) */
    rt_uint32_t result = ((history << FILTER_SHIFT) - history + new_value) >> FILTER_SHIFT;

    /* 更新历史值 */
    s_adc_history[index] = result;

    return result;
}

/* ADC读取线程的入口函数 */
static void adc_sample_thread_entry(void *parameter)
{
    rt_adc_device_t adc_dev;
    /* 确保这里的通道数和 ADC_CH_NUM 定义一致，或者动态分配内存 */
    rt_uint32_t raw_val;
    rt_uint32_t filter_val;
    rt_err_t ret = RT_EOK;
    rt_size_t i;

    /* 查找ADC设备 */
    adc_dev = (rt_adc_device_t)rt_device_find(ADC_DEV_NAME);
    if (adc_dev == RT_NULL)
    {
        rt_kprintf("adc sample run failed! can't find %s device!\n", ADC_DEV_NAME);
        return;
    }

    /*
     * 性能优化1：初始化时统一使能一次
     * 不要放在 while(1) 里面，那是严重的性能浪费
     */
    for (i = 0; i < sizeof(ADC_CHANNELS) / sizeof(ADC_CHANNELS[0]); i++)
    {
        ret = rt_adc_enable(adc_dev, ADC_CHANNELS[i]);
        if (ret != RT_EOK)
        {
            rt_kprintf("Failed to enable adc channel %d\n", ADC_CHANNELS[i]);
            return;
        }
    }

    while (1)
    {
        rt_kprintf("\r\n");

        for (i = 0; i < sizeof(ADC_CHANNELS) / sizeof(ADC_CHANNELS[0]); i++)
        {
            ret = rt_adc_enable(adc_dev, ADC_CHANNELS[i]);
            if (ret != RT_EOK)
            {
                rt_kprintf("Failed to enable adc channel %d\n", ADC_CHANNELS[i]);
                return;
            }
            rt_hw_us_delay(10);

            /* 读取原始值 */
            raw_val = rt_adc_read(adc_dev, ADC_CHANNELS[i]);

            /* 执行快速滤波 */
            filter_val = adc_filter_calc(i, raw_val);

            /* 计算电压 (注意整数运算的精度，先乘后除) */
            rt_uint32_t vol = filter_val * 330 / 4096;

            /* 打印部分 */
            rt_kprintf("CH%d: %4d (%d.%02dV) | ", ADC_CHANNELS[i], filter_val, vol / 100, vol % 100);

            /* 最后一个通道后清理行尾 */
            if (i == (sizeof(ADC_CHANNELS) / sizeof(ADC_CHANNELS[0]) - 1))
            {
                rt_kprintf("   ");
            }
        }

        /*
         * 性能优化3：提高刷新频率
         * 之前是循环里sleep，现在是整个扫描完 sleep 一次
         * 50ms ~ 100ms 是人眼观察最舒适的区间
         */
        rt_thread_mdelay(50);
    }
}
/* MSH命令函数，用于启动和管理线程 */
static int adc_sample(int argc, char *argv[])
{
    if (adc_thread != RT_NULL)
    {
        rt_kprintf("ADC sampling thread is already running.\n");
        return RT_ERROR;
    }

    /* 创建并启动线程 */
    adc_thread = rt_thread_create("adc_sample",
                                  adc_sample_thread_entry,
                                  RT_NULL,
                                  1024,
                                  20,
                                  10);
    if (adc_thread != RT_NULL)
    {
        rt_thread_startup(adc_thread);
    }
    else
    {
        rt_kprintf("Failed to create ADC sampling thread.\n");
        return RT_ERROR;
    }


    /* 恢复默认的信号处理 */
    signal(SIGINT, SIG_DFL);

    return RT_EOK;
}
/* 导出到 msh 命令列表中 */
MSH_CMD_EXPORT(adc_sample, adc convert sample for channel 8-9-10);



/*
 * Copyright (c) 2006-2018, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2018-08-15     misonyo      first implementation.
 */
/*
 * 程序清单：这是一个 串口 设备使用例程
 * 例程导出了 uart_sample 命令到控制终端
 * 命令调用格式：uart_sample uart2
 * 命令解释：命令第二个参数是要使用的串口设备名称，为空则使用默认的串口设备
 * 程序功能：通过串口输出字符串"hello RT-Thread!"，然后错位输出输入的字符
*/
#include <rtthread.h>
#define SAMPLE_UART_NAME       "uart2"      /* 串口设备名称 */

/* 用于接收消息的信号量 */
static struct rt_semaphore rx_sem;
static rt_device_t serial;

/* 接收数据回调函数 */
static rt_err_t uart_input(rt_device_t dev, rt_size_t size)
{
    /* 串口接收到数据后产生中断，调用此回调函数，然后发送接收信号量 */
    rt_sem_release(&rx_sem);
    return RT_EOK;
}

static void serial_thread_entry(void *parameter)
{
    char ch;
    while (1)
    {
        /* 从串口读取一个字节的数据，没有读取到则等待接收信号量 */
        while (rt_device_read(serial, -1, &ch, 1) != 1)
        {
            /* 阻塞等待接收信号量，等到信号量后再次读取数据 */
            rt_sem_take(&rx_sem, RT_WAITING_FOREVER);
        }
        /* 读取到的数据通过串口错位输出 */
        rt_device_write(serial, 0, &ch, 1);
        // rt_kprintf("%c", ch);
    }
}

static int uart_sample(int argc, char *argv[])
{
    rt_err_t ret = RT_EOK;
    char uart_name[RT_NAME_MAX];
    char str[] = "hello RT-Thread!\r\n";
    if (argc == 2)
    {
        rt_strncpy(uart_name, argv[1], RT_NAME_MAX);
    }
    else
    {
        rt_strncpy(uart_name, SAMPLE_UART_NAME, RT_NAME_MAX);
    }
    /* 查找串口设备 */
    serial = rt_device_find(uart_name);
    if (!serial)
    {
        rt_kprintf("find %s failed!\n", uart_name);
        return RT_ERROR;
    }
    /* 初始化信号量 */
    rt_sem_init(&rx_sem, "rx_sem", 0, RT_IPC_FLAG_FIFO);
    /* 以读写及中断接收方式打开串口设备 */
    rt_device_open(serial, RT_DEVICE_OFLAG_RDWR | RT_DEVICE_FLAG_INT_RX);
    /* 设置接收回调函数 */
    rt_device_set_rx_indicate(serial, uart_input);
    /* 发送字符串 */
    rt_device_write(serial, 0, str, (sizeof(str) - 1));
    /* 创建 serial 线程 */
    rt_thread_t thread = rt_thread_create("serial", serial_thread_entry, RT_NULL, 1024, 25, 10);
    /* 创建成功则启动线程 */
    if (thread != RT_NULL)
    {
        rt_thread_startup(thread);
    }
    else
    {
        ret = RT_ERROR;
    }
    return ret;
}
/* 导出到 msh 命令列表中 */
MSH_CMD_EXPORT(uart_sample, uart device sample);