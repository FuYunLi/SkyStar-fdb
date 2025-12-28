#ifndef __INA226_H__
#define __INA226_H__

#include <rtthread.h>
#include <rtdevice.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* INA226寄存器地址 */
#define INA226_REG_CONFIG        0x00
#define INA226_REG_SHUNT_VOLT    0x01
#define INA226_REG_BUS_VOLT      0x02
#define INA226_REG_POWER         0x03
#define INA226_REG_CURRENT       0x04
#define INA226_REG_CALIB         0x05
#define INA226_REG_MASK_ENABLE   0x06
#define INA226_REG_ALERT_LIMIT   0x07
#define INA226_REG_MANUF_ID      0xFE
#define INA226_REG_DIE_ID        0xFF

/* 配置：平均次数(AVG)选项 */
typedef enum
{
    INA226_AVG_1   = 0,
    INA226_AVG_4   = 1,
    INA226_AVG_16  = 2,
    INA226_AVG_64  = 3,
    INA226_AVG_128 = 4,
    INA226_AVG_256 = 5,
    INA226_AVG_512 = 6,
    INA226_AVG_1024= 7,
} ina226_avg_t;

/* 转换时间(CT)选项 */
typedef enum
{
    INA226_CT_140US = 0,
    INA226_CT_204US = 1,
    INA226_CT_332US = 2,
    INA226_CT_588US = 3,
    INA226_CT_1100US= 4,
    INA226_CT_2116US= 5,
    INA226_CT_4156US= 6,
    INA226_CT_8244US= 7,
} ina226_ct_t;

/* 工作模式 */
typedef enum
{
    INA226_MODE_POWERDOWN         = 0,
    INA226_MODE_SHUNT_TRIG        = 1,
    INA226_MODE_BUS_TRIG          = 2,
    INA226_MODE_SHUNT_BUS_TRIG    = 3,
    INA226_MODE_ADC_OFF           = 4,
    INA226_MODE_SHUNT_CONT        = 5,
    INA226_MODE_BUS_CONT          = 6,
    INA226_MODE_SHUNT_BUS_CONT    = 7,
} ina226_mode_t;

typedef struct
{
    struct rt_i2c_bus_device *bus;
    rt_uint8_t addr_7bit;   /* 7位地址，如0x40 */
    float r_shunt_ohms;     /* 采样电阻 */
    float current_lsb_a;    /* A/LSB，依据max_current计算 */
    float power_lsb_w;      /* W/LSB = 25 * current_lsb */
    rt_mutex_t lock;
} ina226_t;

/* Alert类型（由Mask/Enable功能选择） */
typedef enum
{
    INA226_ALERT_SOL = 0, /* Shunt Voltage Over-Limit */
    INA226_ALERT_SUL,     /* Shunt Voltage Under-Limit */
    INA226_ALERT_BOL,     /* Bus Voltage Over-Limit */
    INA226_ALERT_BUL,     /* Bus Voltage Under-Limit */
    INA226_ALERT_POL,     /* Power Over-Limit */
} ina226_alert_t;

/* 创建并初始化设备（会配置CONFIG和CALIB） */
ina226_t *ina226_init(const char *i2c_bus_name,
                      rt_uint8_t addr_7bit,
                      float r_shunt_ohms,
                      float max_current_a,
                      ina226_avg_t avg,
                      ina226_ct_t vbus_ct,
                      ina226_ct_t vshunt_ct,
                      ina226_mode_t mode);

/* 重新计算并写入校准值（变更最大电流/采样电阻时） */
rt_err_t ina226_set_calibration(ina226_t *dev, float r_shunt_ohms, float max_current_a);

/* 读数接口（单位：V/A/W） */
rt_err_t ina226_read_bus_voltage(ina226_t *dev, float *volts);
rt_err_t ina226_read_shunt_voltage(ina226_t *dev, float *volts);
rt_err_t ina226_read_current(ina226_t *dev, float *amps);
rt_err_t ina226_read_power(ina226_t *dev, float *watts);

/* Alert 配置：
 * type:
 *   - SOL/SUL: limit_value单位为V（分流电压，允许负值）
 *   - BOL/BUL: limit_value单位为V（母线电压，非负）
 *   - POL:     limit_value单位为W（功率，非负）
 * latch:      1=锁存（保持到读寄存器清除），0=非锁存
 * active_high:1=ALERT脚高电平有效，0=低电平有效
 */
rt_err_t ina226_config_alert(ina226_t *dev,
                             ina226_alert_t type,
                             float limit_value,
                             rt_bool_t latch,
                             rt_bool_t active_high);

/* 关闭/禁用当前Alert功能（清除功能选择位，不改阈值） */
rt_err_t ina226_disable_alert(ina226_t *dev);

/* 释放设备 */
void ina226_deinit(ina226_t *dev);

#ifdef __cplusplus
}
#endif

#endif /* __INA226_H__ */