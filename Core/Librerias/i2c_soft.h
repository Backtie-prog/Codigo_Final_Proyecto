/* .------------------------------------------------------------------------.
 * | @file   i2c_soft.h                                            ( o.o)~~ |
 * |                                                                        |
 * | @brief  I2C por software (bit-bang) en PB12 = SCL y PB13 = SDA.        |
 * |         En el STM32F401 esos pines no tienen I2C por hardware.         |
 * |                                                                        |
 * | Ofrece HAL_I2C_Master_Transmit() con la misma firma que la HAL, asi la |
 * | libreria LCD_I2C funciona sin cambios. Por eso el modulo HAL I2C queda |
 * | desactivado en stm32f4xx_hal_conf.h.                                   |
 * '------------------------------------------------------------------------' */
#ifndef I2C_SOFT_H
#define I2C_SOFT_H

#include "stm32f4xx_hal.h"
#include <stdbool.h>

#ifndef HAL_I2C_MODULE_ENABLED
/* Handle de compatibilidad: la libreria LCD_I2C solo pasa su direccion. */
typedef struct
{
  uint8_t sin_uso;
} I2C_HandleTypeDef;

/* Escribe Size bytes en DevAddress (direccion de 8 bits, como en la HAL).
 * Devuelve HAL_OK si el esclavo confirmo (ACK) todos los bytes. */
HAL_StatusTypeDef HAL_I2C_Master_Transmit(I2C_HandleTypeDef *hi2c, uint16_t DevAddress,
                                          uint8_t *pData, uint16_t Size, uint32_t Timeout);
#endif

extern I2C_HandleTypeDef hi2c_soft;

/* Suelta el bus y lo libera si un esclavo quedo reteniendo SDA.
 * Llamar despues de hcsr04_init(): usa el contador libre de TIM1 (1 MHz). */
void i2c_soft_init(void);

/* true si SCL y SDA estan en alto (bus libre y con sus pull-up). */
bool i2c_soft_bus_libre(void);

/* true si algun esclavo responde (ACK) en 'dir' (8 bits). No escribe datos. */
bool i2c_soft_responde(uint8_t dir);

/* Lo que se envie a 'de' llega a 'a': deja usar otra direccion sin tocar la
 * libreria que la tiene fija (LCD_ADDR). a = de quita el alias. */
void i2c_soft_alias(uint8_t de, uint8_t a);

#endif /* I2C_SOFT_H */
