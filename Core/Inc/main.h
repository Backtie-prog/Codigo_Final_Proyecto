/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32f4xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "i2c_soft.h"   /* I2C por software en PB12/PB13 (LCD) */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

void HAL_TIM_MspPostInit(TIM_HandleTypeDef *htim);

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define M1_IN4_Pin GPIO_PIN_0
#define M1_IN4_GPIO_Port GPIOA
#define M1_IN3_Pin GPIO_PIN_1
#define M1_IN3_GPIO_Port GPIOA
#define M1_IN2_Pin GPIO_PIN_2
#define M1_IN2_GPIO_Port GPIOA
#define M1_IN1_Pin GPIO_PIN_3
#define M1_IN1_GPIO_Port GPIOA
#define M2_IN1_Pin GPIO_PIN_4
#define M2_IN1_GPIO_Port GPIOA
#define M2_IN2_Pin GPIO_PIN_5
#define M2_IN2_GPIO_Port GPIOA
#define M2_IN3_Pin GPIO_PIN_6
#define M2_IN3_GPIO_Port GPIOA
#define M2_IN4_Pin GPIO_PIN_7
#define M2_IN4_GPIO_Port GPIOA
#define M3_IN4_Pin GPIO_PIN_0
#define M3_IN4_GPIO_Port GPIOB
#define M3_IN3_Pin GPIO_PIN_1
#define M3_IN3_GPIO_Port GPIOB
#define M3_IN2_Pin GPIO_PIN_2
#define M3_IN2_GPIO_Port GPIOB
#define M3_IN1_Pin GPIO_PIN_10
#define M3_IN1_GPIO_Port GPIOB
#define I2C_SCL_Pin GPIO_PIN_12
#define I2C_SCL_GPIO_Port GPIOB
#define I2C_SDA_Pin GPIO_PIN_13
#define I2C_SDA_GPIO_Port GPIOB
#define FC51_Pin GPIO_PIN_14
#define FC51_GPIO_Port GPIOB
#define FC51_EXTI_IRQn EXTI15_10_IRQn
#define BT_TX_Pin GPIO_PIN_9
#define BT_TX_GPIO_Port GPIOA
#define BT_RX_Pin GPIO_PIN_10
#define BT_RX_GPIO_Port GPIOA
#define TRIG_Pin GPIO_PIN_3
#define TRIG_GPIO_Port GPIOB
#define ECHO_Pin GPIO_PIN_4
#define ECHO_GPIO_Port GPIOB
#define ECHO_EXTI_IRQn EXTI4_IRQn

/* USER CODE BEGIN Private defines */
/* La libreria LCD_I2C usa el handle externo 'i2c_pin': se enlaza con el
 * I2C por software (i2c_soft.c), que ofrece HAL_I2C_Master_Transmit(). */
#define i2c_pin  hi2c_soft
/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
