#include <rtthread.h>
#include <rtdevice.h>
#include <multi_button.h>

#include "foundation_study_switch.h"

extern uint8_t is_wav_play_test;


/* 三个按键的引脚定义 */
#define KEY1_PIN    (0)
#define KEY2_PIN    (72)
#define KEY3_PIN    (45)

/* 多个按键对象 */
static struct button btn1;
static struct button btn2;
static struct button btn3;

/* 针对每个按键的读引脚函数 */
static uint8_t key1_read_pin(void)
{
    return rt_pin_read(KEY1_PIN);
}

static uint8_t key2_read_pin(void)
{
    return rt_pin_read(KEY2_PIN);
}

static uint8_t key3_read_pin(void)
{
    return rt_pin_read(KEY3_PIN);
}

extern rt_thread_t tid_fusion;
extern rt_thread_t sys_mon_tid;
extern int wav_play(const char *filename, int volume);

/* 统一的事件回调，通过指针判断是哪个按键 */
static void button_callback(void *btn)
{
    uint32_t evt = get_button_event((struct button *)btn);
    const char *name = "KEY?";

    if ((struct button *)btn == &btn1) name = "KEY1";
    else if ((struct button *)btn == &btn2) name = "KEY2";
    else if ((struct button *)btn == &btn3) name = "KEY3";

    switch (evt)
    {
    case PRESS_DOWN:
        rt_kprintf("%s press down\n", name);
        break;

    case PRESS_UP:
        rt_kprintf("%s press up\n", name);
        break;

    case PRESS_REPEAT:
        rt_kprintf("%s press repeat\n", name);
        break;

    case SINGLE_CLICK:
        rt_kprintf("%s single click\n", name);
        if ((struct button *)btn == &btn3)
        {
            if (tid_fusion != RT_NULL)
            {
                rt_thread_delete(tid_fusion);
            }
            if (tid_fusion != RT_NULL)
            {
                rt_thread_delete(sys_mon_tid);
            }

            rt_thread_mdelay(500);
            foundation_study_resource_switch(FS_I2S_AUDIO_ENABLE);
            rt_thread_mdelay(50);
            is_wav_play_test = 1;
            rt_thread_mdelay(10);
            foundation_study_resource_switch(FS_AUDIO_ENABLE);

        }
        break;

    case DOUBLE_CLICK:
        rt_kprintf("%s double click\n", name);
        break;

    case LONG_PRESS_START:
        rt_kprintf("%s long press start\n", name);
        break;

    case LONG_PRESS_HOLD:
        rt_kprintf("%s long press hold\n", name);
        break;

    default:
        break;
    }
}

/* 后台 tick 线程，每 5ms 调一次 button_ticks */
static void btn_thread_entry(void *p)
{
    while (1)
    {
        rt_thread_delay(RT_TICK_PER_SECOND / 200); /* 5ms */
        button_ticks();
    }
}

int multi_button_test(void)
{
    rt_thread_t thread = RT_NULL;

    /* 创建后台 tick 线程 */
    thread = rt_thread_create("btn", btn_thread_entry, RT_NULL, 1024, 10, 10);
    if (thread == RT_NULL)
    {
        return RT_ERROR;
    }
    rt_thread_startup(thread);

    /* 配置按键引脚模式
       如果无外部上拉, 可改为 PIN_MODE_INPUT_PULLUP */
    rt_pin_mode(KEY1_PIN, PIN_MODE_INPUT);
    rt_pin_mode(KEY2_PIN, PIN_MODE_INPUT);
    rt_pin_mode(KEY3_PIN, PIN_MODE_INPUT);

    /* 初始化三个按键，低电平为按下 */
    button_init(&btn1, key1_read_pin, PIN_HIGH);
    button_init(&btn2, key2_read_pin, PIN_HIGH);
    button_init(&btn3, key3_read_pin, PIN_HIGH);

    /* 绑定各类事件到统一回调 */
    button_attach(&btn1, PRESS_DOWN,       button_callback);
    button_attach(&btn1, PRESS_UP,         button_callback);
    button_attach(&btn1, PRESS_REPEAT,     button_callback);
    button_attach(&btn1, SINGLE_CLICK,     button_callback);
    button_attach(&btn1, DOUBLE_CLICK,     button_callback);
    button_attach(&btn1, LONG_PRESS_START, button_callback);
    button_attach(&btn1, LONG_PRESS_HOLD,  button_callback);

    button_attach(&btn2, PRESS_DOWN,       button_callback);
    button_attach(&btn2, PRESS_UP,         button_callback);
    button_attach(&btn2, PRESS_REPEAT,     button_callback);
    button_attach(&btn2, SINGLE_CLICK,     button_callback);
    button_attach(&btn2, DOUBLE_CLICK,     button_callback);
    button_attach(&btn2, LONG_PRESS_START, button_callback);
    button_attach(&btn2, LONG_PRESS_HOLD,  button_callback);

    button_attach(&btn3, PRESS_DOWN,       button_callback);
    button_attach(&btn3, PRESS_UP,         button_callback);
    button_attach(&btn3, PRESS_REPEAT,     button_callback);
    button_attach(&btn3, SINGLE_CLICK,     button_callback);
    button_attach(&btn3, DOUBLE_CLICK,     button_callback);
    button_attach(&btn3, LONG_PRESS_START, button_callback);
    button_attach(&btn3, LONG_PRESS_HOLD,  button_callback);

    /* 启动三个按键 */
    button_start(&btn1);
    button_start(&btn2);
    button_start(&btn3);

    return RT_EOK;
}
INIT_APP_EXPORT(multi_button_test);