#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f4xx_hal.h"

void Error_Handler(void);

#define CORE_LED_Pin GPIO_PIN_2
#define CORE_LED_GPIO_Port GPIOB
#define ONEWIRE_Pin GPIO_PIN_8
#define ONEWIRE_GPIO_Port GPIOA
#define STEPPER_STEP_Pin GPIO_PIN_15
#define STEPPER_STEP_GPIO_Port GPIOA
#define STEPPER_DIR_Pin GPIO_PIN_4
#define STEPPER_DIR_GPIO_Port GPIOD
#define STEPPER_ENN_Pin GPIO_PIN_7
#define STEPPER_ENN_GPIO_Port GPIOD
#define TF_DET_Pin GPIO_PIN_3
#define TF_DET_GPIO_Port GPIOD

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
