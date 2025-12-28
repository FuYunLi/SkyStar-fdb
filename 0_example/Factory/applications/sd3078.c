#include <rtthread.h>
#include <rtdevice.h>
#include <time.h>
#include <drivers/rtc.h>
#include "sd3078.h"
#include "board.h"
#include <rtdbg.h>

/* 外部RTC SD3078 slave address */
#define EXRTC_ADDR (0x64 >> 1)

/* 外部RTC SD3078 time register */
#define REG_SEC 0x00
#define REG_MIN 0x01
#define REG_HOUR 0x02
#define REG_WEEK 0x03
#define REG_DAY 0x04
#define REG_MON 0x05
#define REG_YEAR 0x06
/* 外部RTC SD3078 control register */
#define CTR1_REG 0x0F
#define CTR2_REG 0x10
#define CTR3_REG 0x11

/*****************SD3078 Timer Counter Register ****************/
#define TCOUNT_REG1 0x13
#define TCOUNT_REG2 0x14
#define TCOUNT_REG3 0x15
/******************** Battery Register ********************/
#define CHG_MG_REG 0x18 //充电管理寄存器地址
#define BAT_HREG 0x1A	//电量最高位寄存器地址
#define BAT_LREG 0x1B	//电量低八位寄存器地址
/*********************** ID Register **********************/
#define ID_ADDR 0x72 // ID号起始地址
/********************** 中断使能宏定义 **********************/
#define EXRTC_INTDE 0x04 //倒计时中断
#define EXRTC_INTAE 0x02 //报警中断
#define EXRTC_INTFE 0x01 //频率中断
/*********************** USER RAM Register **********************/
#define USER_RAM_REG 0x2C //用户寄存器起始地址

#define EXRTC_INT_PIN 67		 /*外部RTC中断引脚*/
#define EXRTC_I2C_BUS "i2c1" /* i2c linked */
#define EXRTC_DEVICE_NAME "rtc"	 /* register device name */
								 /*定义rtc秒中断信号量控制块*/
rt_sem_t exrtc_sec_sem = RT_NULL;

static struct rt_device exrtc_dev; /* exrtc device */
Rtc_Typedef rtcTime;
uint8_t exrtc_buf[16] = {0};

static unsigned char bcd_to_hex(unsigned char data)
{
	unsigned char temp;

	temp = ((data >> 4) * 10 + (data & 0x0f));
	return temp;
}

static unsigned char hex_to_bcd(unsigned char data)
{
	unsigned char temp;

	temp = (((data / 10) << 4) + (data % 10));
	return temp;
}

static int get_week_day(unsigned char reg_week_day)
{
	int i, tm_wday = -1;

	for (i = 0; i < 7; i++)
	{
		if (reg_week_day & 0x01)
		{
			tm_wday = i;
			break;
		}
		reg_week_day >>= 1;
	}

	return tm_wday;
}

static rt_err_t exrtc_read_reg(rt_device_t dev, rt_uint8_t reg, rt_uint8_t *data, rt_uint8_t data_size)
{
	struct rt_i2c_msg msg[2];
	struct rt_i2c_bus_device *i2c_bus = RT_NULL;

	RT_ASSERT(dev != RT_NULL);

	i2c_bus = (struct rt_i2c_bus_device *)dev->user_data;
	msg[0].addr = EXRTC_ADDR;
	msg[0].flags = RT_I2C_WR;
	msg[0].len = 1;
	msg[0].buf = &reg;
	msg[1].addr = EXRTC_ADDR;
	msg[1].flags = RT_I2C_RD;
	msg[1].len = data_size;
	msg[1].buf = data;

	if (rt_i2c_transfer(i2c_bus, msg, 2) == 2)
	{
		return RT_EOK;
	}
	else
	{
		LOG_E("i2c bus read failed!\r\n");
		return -RT_ERROR;
	}
}

static rt_err_t exrtc_write_reg(rt_device_t dev, rt_uint8_t reg, rt_uint8_t *data, rt_uint8_t data_size)
{
	struct rt_i2c_msg msg[2];
	struct rt_i2c_bus_device *i2c_bus = RT_NULL;

	RT_ASSERT(dev != RT_NULL);

	i2c_bus = (struct rt_i2c_bus_device *)dev->user_data;
	msg[0].addr = EXRTC_ADDR;
	msg[0].flags = RT_I2C_WR;
	msg[0].len = 1;
	msg[0].buf = &reg;
	msg[1].addr = EXRTC_ADDR;
	msg[1].flags = RT_I2C_WR | RT_I2C_NO_START;
	msg[1].len = data_size;
	msg[1].buf = data;
	if (rt_i2c_transfer(i2c_bus, msg, 2) == 2)
	{
		return RT_EOK;
	}
	else
	{
		LOG_E("i2c bus write failed!\r\n");
		return -RT_ERROR;
	}
}

/*
*********************************************************************************************************
*	函 数 名: exrtc_write_enable
*	功能说明: exrtc写保护，
*	参    数: 无
*	返 回 值: 无
*
*********************************************************************************************************
*/
static void exrtc_write_enable(rt_device_t dev)
{
	uint8_t wdata = 0;
	exrtc_read_reg(dev, CTR2_REG, &wdata, 1);
	wdata |= 0x80;
	exrtc_write_reg(dev, CTR2_REG, &wdata, 1);
	wdata = 0x84;
	exrtc_write_reg(dev, CTR1_REG, &wdata, 1);
}
/*
*********************************************************************************************************
*	函 数 名: exrtc_write_disable
*	功能说明: exrtc写保护关闭
*	参    数: 无
*	返 回 值: 无
*
*********************************************************************************************************
*/
static void exrtc_write_disable(rt_device_t dev)
{
	uint8_t wdata = 0;
	exrtc_read_reg(dev, CTR2_REG, &wdata, 1);
	wdata &= 0x7F;
	exrtc_write_reg(dev, CTR2_REG, &wdata, 1);
	wdata = 0x00;
	exrtc_write_reg(dev, CTR1_REG, &wdata, 1);
}

static rt_err_t rt_exrtc_open(rt_device_t dev, rt_uint16_t flag)
{
	if (dev->rx_indicate != RT_NULL)
	{
		/* open interrupt */
	}

	return RT_EOK;
}

static rt_size_t rt_exrtc_read(rt_device_t dev, rt_off_t pos, void *buffer, rt_size_t size)
{
	return RT_EOK;
}

static rt_err_t rt_exrtc_control(rt_device_t dev, int cmd, void *args)
{
	rt_err_t ret = RT_EOK;
	time_t *time;
	struct tm time_temp;
	rt_uint8_t buff[7];

	RT_ASSERT(dev != RT_NULL);
	rt_memset(&time_temp, 0, sizeof(struct tm));

	switch (cmd)
	{
	/* get time */
	case RT_DEVICE_CTRL_RTC_GET_TIMEVAL:
		time = (time_t *)args;
		ret = exrtc_read_reg(dev, REG_SEC, buff, 7);
		if (ret == RT_EOK)
		{
			time_temp.tm_year = bcd_to_hex(buff[6]) + 2000 - 1900;
			time_temp.tm_mon = bcd_to_hex(buff[5] & 0x1f);
			time_temp.tm_mday = bcd_to_hex(buff[4] & 0x3f);
			time_temp.tm_hour = bcd_to_hex(buff[2] & 0x3f);
			time_temp.tm_min = bcd_to_hex(buff[1] & 0x7f);
			time_temp.tm_sec = bcd_to_hex(buff[0] & 0x7f);
			*time = mktime(&time_temp);
		}
	    rt_kprintf("RTC: get rtc_time %d-%02d-%02d %02d:%02d:%02d\n",
           time_temp.tm_year,           // 年份
           time_temp.tm_mon,            // 月份（1-12）
           time_temp.tm_mday,         // 日
           time_temp.tm_hour,         // 时
           time_temp.tm_min,          // 分
           time_temp.tm_sec);         // 秒
		break;

	/* set time */
	case RT_DEVICE_CTRL_RTC_SET_TIME:
	{
		struct tm *time_new;

		time = (time_t *)args;
		time_new = localtime(time);

		buff[6] = hex_to_bcd(time_new->tm_year + 1900 - 2000);
		buff[5] = hex_to_bcd(time_new->tm_mon + 1);
		buff[4] = hex_to_bcd(time_new->tm_mday);
		buff[3] = hex_to_bcd(time_new->tm_wday + 0); /*SD3078时钟芯片 00对应星期天,01对应星期一,依次类推.*/
		buff[2] = hex_to_bcd(time_new->tm_hour) | 0x80; /*SD3078时钟芯片设置为24小时制*/
		buff[1] = hex_to_bcd(time_new->tm_min);
		buff[0] = hex_to_bcd(time_new->tm_sec);
		exrtc_write_enable(dev);
		ret = exrtc_write_reg(dev, REG_SEC, buff, 7);
		exrtc_write_disable(dev);
	}
	break;
#ifdef RT_USING_ALARM
	/* get alarm time */
	case RT_DEVICE_CTRL_RTC_GET_ALARM:
	{
		struct rt_rtc_wkalarm *alm_time;
		rt_uint8_t state[3] = {0x00};

		ret = rx8900_read_reg(dev, REG_ALM_MIN, buff, 2);
		if (ret != RT_EOK)
		{
			return -RT_ERROR;
		}
		alm_time = (struct rt_rtc_wkalarm *)args;
		alm_time->tm_hour = bcd_to_hex(buff[1] & 0x7f);
		alm_time->tm_min = bcd_to_hex(buff[0] & 0x7f);
		alm_time->tm_sec = 0; /* hardware alarm precision is 1 minute */

		ret = rx8900_read_reg(dev, RGE_EXT, state, 3);
		if (ret != RT_EOK)
		{
			return -RT_ERROR;
		}
		if (state[0] & VALUE_EXT_WADA)
		{	/* day alarm */
			/* todo, RTT not supported temporarily */
		}
		else
		{	/* week day alarm */
			/* todo, RTT not supported temporarily */
		}
	}
	break;

	/* set alarm time */
	case RT_DEVICE_CTRL_RTC_SET_ALARM:
	{
		struct rt_rtc_wkalarm *alm_time;
		rt_uint8_t ctrl[2] = {0x00};

		alm_time = (struct rt_rtc_wkalarm *)args;
		buff[2] = ALM_DISABLE(0x00);						 /* week and day alarm disable */
		buff[1] = hex_to_bcd(ALM_ENABLE(alm_time->tm_hour)); /* enable, alarm when hours and minutes match */
		buff[0] = hex_to_bcd(ALM_ENABLE(alm_time->tm_min));

		ret = rx8900_read_reg(dev, REG_FLAG, ctrl, 2);
		if (ret != RT_EOK)
		{
			return -RT_ERROR;
		}
		if (ctrl[0] & VALUE_EXT_WADA)
		{	/* day alarm */
			/* todo, RTT not supported temporarily */
		}
		else
		{	/* week day alarm */
			/* todo, RTT not supported temporarily */
		}

		/* write to hardware */
		ret = rx8900_write_reg(dev, REG_ALM_MIN, buff, 3);
		if (ret != RT_EOK)
		{
			return -RT_ERROR;
		}

		/* clear alarm flag */
		ctrl[1] &= ~VALUE_FLAG_AF;
		ret = rx8900_write_reg(dev, REG_FLAG, &ctrl[1], 1);
	}
	break;
#endif
	default:
		break;
	}
	return ret;
}

/*
*********************************************************************************************************
*	函 数 名: exrtc_int_callback
*	功能说明: 外部RTC的中断回调函数
*	参    数: 无
*	返 回 值: 无
*
*********************************************************************************************************
*/
static void exrtc_int_callback(void *args)
{
	rt_sem_release(exrtc_sec_sem);
}

/*
*********************************************************************************************************
*	函 数 名: rx8900_int_pin_config
*	功能说明: rx8900的中断引脚配置
*	参    数: 无
*	返 回 值: 无
*
*********************************************************************************************************
*/
// static void exrtc_int_pin_config(void)
//{
//	struct rt_pin_irq_hdr intpin;

//	rt_pin_mode(EXRTC_INT_PIN, GPIO_Mode_IPD);
//	intpin = get_extpin_irq_hdr(0);
//
//	intpin.pin = EXRTC_INT_PIN;
//	intpin.mode = PIN_IRQ_MODE_FALLING;
//	intpin.hdr = (void*)rt_pin_attach_irq(EXRTC_INT_PIN,PIN_IRQ_MODE_FALLING,exrtc_int_callback,"exrtc interrupt");
//	intpin.args = RT_NULL;
//	rt_pin_irq_enable(EXRTC_INT_PIN,PIN_IRQ_ENABLE);
//
//}

/*
 *  @brief  Init rx8900 and register into RT-Thread device
 *  @return 'RT_EOK' when  rx8900 init completed successfully,
 *          '-RT_ERROR' when something went wrong.
 */
int rt_hw_exrtc_init(void)
{
	struct rt_i2c_bus_device *i2c_bus = RT_NULL;
	rt_uint8_t flags = 0;

	i2c_bus = rt_i2c_bus_device_find(EXRTC_I2C_BUS);
	if (i2c_bus == RT_NULL)
	{
		LOG_E("i2c bus device %s not found!\r\n", EXRTC_I2C_BUS);
		return -RT_ERROR;
	}

	/* register rtc device */
	exrtc_dev.type = RT_Device_Class_RTC;
	exrtc_dev.init = RT_NULL;
	exrtc_dev.open = rt_exrtc_open;
	exrtc_dev.close = RT_NULL;
	exrtc_dev.read = rt_exrtc_read;
	exrtc_dev.write = RT_NULL;
	exrtc_dev.control = rt_exrtc_control;
	exrtc_dev.user_data = (void *)i2c_bus; /* save i2cbus */
	rt_device_register(&exrtc_dev, EXRTC_DEVICE_NAME, RT_DEVICE_FLAG_RDWR);

	exrtc_write_enable(&exrtc_dev);
	flags = 0x21 | 0x80;
	exrtc_write_reg(&exrtc_dev, CTR2_REG, &flags, 1);
	flags = 0x0F;
	exrtc_write_reg(&exrtc_dev, CTR3_REG, &flags, 1);
	flags = 0x02; //充电功能不能开启
	exrtc_write_reg(&exrtc_dev, CHG_MG_REG, &flags, 1);
	exrtc_write_disable(&exrtc_dev);

	LOG_D("the rtc of exrtc sd3078 init succeed!\r\n");

	return RT_EOK;
}

/*
*********************************************************************************************************
*	函 数 名: rt_exrtc_config
*	功能说明: sd3078配置
*	参    数: 无
*	返 回 值: 无
*
*********************************************************************************************************
*/
int rt_exrtc_config(void)
{
	rt_hw_exrtc_init();
	/*创建按键信号量*/
	exrtc_sec_sem = rt_sem_create("exrtc_sec_sem", 0, RT_IPC_FLAG_FIFO);
	if (exrtc_sec_sem == RT_NULL)
	{
		rt_kprintf("exrtc_sec_sem create Fail!\r\n");
	}
	return 0;
}

INIT_COMPONENT_EXPORT(rt_exrtc_config);

void get_sd3078_bat_voltage(void)
{
	uint8_t bar_buf[2] = {0};
	int value;

	exrtc_read_reg(&exrtc_dev, BAT_HREG, bar_buf, 2);
	value = (bar_buf[0] >> 7) * 255 + bar_buf[1];

	rt_kprintf("rtc bat voltage : %d.%d%d\n", value / 100, value % 100 / 10, value % 10);
}

void sd3078_read(void)
{
	struct tm time_temp;
	uint8_t buff[7];
	uint8_t sn_buf[8] = {0};
	exrtc_read_reg(&exrtc_dev, ID_ADDR, sn_buf, 8);
	rt_kprintf("exrtc sn : %02x-%02x-%02x-%02x-%02x-%02x-%02x%02x\n", sn_buf[0], sn_buf[1], sn_buf[2], sn_buf[3], sn_buf[4], sn_buf[5], sn_buf[7], sn_buf[7]);
	get_sd3078_bat_voltage();
	exrtc_read_reg(&exrtc_dev, REG_SEC, buff, 7);
	time_temp.tm_year = bcd_to_hex(buff[6]) + 2000;
	time_temp.tm_mon = bcd_to_hex(buff[5] & 0x1f);
	time_temp.tm_mday = bcd_to_hex(buff[4] & 0x3f);
    time_temp.tm_wday = bcd_to_hex(buff[3] & 0x07);
	time_temp.tm_hour = bcd_to_hex(buff[2] & 0x3f); //
	time_temp.tm_min = bcd_to_hex(buff[1] & 0x7f);
	time_temp.tm_sec = bcd_to_hex(buff[0] & 0x7f);

	rt_kprintf("%d-%02d-%02d %02d:%02d:%02d --week:%01d\n", time_temp.tm_year, time_temp.tm_mon, time_temp.tm_mday, time_temp.tm_hour, time_temp.tm_min, time_temp.tm_sec, time_temp.tm_wday);
}
MSH_CMD_EXPORT(sd3078_read, exrtc read function);

int get_local_time(Rtc_Typedef *rtc)
{
	time_t now;
	time_t timestamp;
	struct tm *tm_now;

	rt_memset(rtc, 0, sizeof(rtc));
	time(&now);

	tm_now = localtime(&now); //取得当地时间

	timestamp = mktime(tm_now);
	rtc->ts = timestamp;
	tm_now->tm_mon = tm_now->tm_mon + 1;
	tm_now->tm_year = tm_now->tm_year + 1900;
	rt_sprintf(rtc->hhmm, "%02d%02d", tm_now->tm_hour, tm_now->tm_min);
	rt_sprintf(rtc->tmie, "%d-%02d-%02d %02d:%02d:%02d", tm_now->tm_year, tm_now->tm_mon, tm_now->tm_mday, tm_now->tm_hour, tm_now->tm_min, tm_now->tm_sec);
	rt_sprintf(rtc->timestamp, "%d000", timestamp);
	if ((tm_now->tm_hour == 0) && (tm_now->tm_min == 0) && (tm_now->tm_sec == 0))
	{
		return 1;
	}
	return 0;
}
