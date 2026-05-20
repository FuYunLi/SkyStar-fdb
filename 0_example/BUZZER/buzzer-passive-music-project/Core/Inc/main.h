#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f4xx_hal.h"

void Error_Handler(void);

#define CORE_LED_Pin GPIO_PIN_2
#define CORE_LED_GPIO_Port GPIOB
#define KEY1_Pin GPIO_PIN_0
#define KEY1_GPIO_Port GPIOA
#define KEY2_Pin GPIO_PIN_8
#define KEY2_GPIO_Port GPIOE
#define KEY3_Pin GPIO_PIN_13
#define KEY3_GPIO_Port GPIOC
#define POT_ADC_Pin GPIO_PIN_0
#define POT_ADC_GPIO_Port GPIOC
#define HX711_DOUT_Pin GPIO_PIN_0
#define HX711_DOUT_GPIO_Port GPIOB
#define HX711_SCK_Pin GPIO_PIN_1
#define HX711_SCK_GPIO_Port GPIOB
#define BUZZER_Pin GPIO_PIN_6
#define BUZZER_GPIO_Port GPIOA
#define WS2812_Pin GPIO_PIN_3
#define WS2812_GPIO_Port GPIOA
#define ONEWIRE_Pin GPIO_PIN_8
#define ONEWIRE_GPIO_Port GPIOA
#define RS485_DE_Pin GPIO_PIN_15
#define RS485_DE_GPIO_Port GPIOD
#define MOTOR1_IN1_Pin GPIO_PIN_5
#define MOTOR1_IN1_GPIO_Port GPIOE
#define MOTOR1_IN2_Pin GPIO_PIN_6
#define MOTOR1_IN2_GPIO_Port GPIOE

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */