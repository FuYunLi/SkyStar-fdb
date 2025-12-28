#ifndef __FOUNDATION_STUDY_SWITCH_H__
#define __FOUNDATION_STUDY_SWITCH_H__

#include <rtthread.h>

/* 
 * 资源切换枚举
 * 命名规则：FS_功能_状态
 * 偶数项 (0, 2, 4...) 对应拨码开关 OFF 状态
 * 奇数项 (1, 3, 5...) 对应拨码开关 ON 状态
 */
typedef enum
{
    /* BIT 1: Audio Power */
    FS_AUDIO_MUTE = 0,          // 默认 (OFF)
    FS_AUDIO_ENABLE,            // 开启 (ON)

    /* BIT 2: ADC / HX711 */
    FS_HX711_DEFAULT,           // 默认 (OFF)
    FS_ADC_PIN_ENABLE,          // 开启 (ON)

    /* BIT 3: SPI / I2S */
    FS_SPI_FLASH_DEFAULT,       // 默认 (OFF)
    FS_I2S_AUDIO_ENABLE,        // 开启 (ON)

    /* BIT 4: Buzzer */
    FS_BUZZER_ACTIVE,           // 默认 (OFF)
    FS_BUZZER_PASSIVE,          // 开启 (ON)

    /* BIT 5: Motor / Servo */
    FS_SERVO_DEFAULT,           // 默认 (OFF)
    FS_DC_MOTOR_ENABLE,         // 开启 (ON)

    /* BIT 6: Encoder */
    FS_EC11_DEFAULT,            // 默认 (OFF)
    FS_MOTOR_ENCODER_ENABLE,    // 开启 (ON)

    /* BIT 7: RGB LED */
    FS_RGB_ONBOARD,             // 默认 (OFF)
    FS_RGB_STRIP_ENABLE,        // 开启 (ON)

    /* BIT 8: Stepper */
    FS_STEPPER_ONBOARD,         // 默认 (OFF)
    FS_STEPPER_EXT_ENABLE,      // 开启 (ON)

    FS_ITEM_MAX                 // 计数哨兵
} fs_switch_item_t;

int foundation_study_resource_init(void);
int foundation_study_resource_switch(fs_switch_item_t item);

#endif