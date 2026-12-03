/* .------------------------------------------------------------------------.
 * | @file   hcsr04.h                                             [o o] ))) |
 * |                                                                        |
 * | @brief  Sensor ultrasonico HC-SR04. Trigger en PB3, Echo en PB4        |
 * |         (EXTI4 en ambos flancos + contador libre de TIM1, 1 us por     |
 * |         cuenta, 16 bits).                                              |
 * '------------------------------------------------------------------------' */
#ifndef HCSR04_H
#define HCSR04_H

#include "main.h"

#define HCSR04_TIMEOUT_MS    30U   /* sin eco en 30 ms = sin usuario */
#define HCSR04_US_POR_CM     58U
#define HCSR04_SIN_ECO_CM    9999U /* valor usado cuando no hay eco valido */

/* LISTO y SIN_ECO van al final: "st >= HCSR04_LISTO" = medicion terminada. */
typedef enum
{
  HCSR04_LIBRE = 0,   /* no hay medicion en curso */
  HCSR04_OCUPADO,     /* esperando el eco */
  HCSR04_LISTO,       /* medicion terminada */
  HCSR04_SIN_ECO      /* vencio el tiempo de espera */
} hcsr04_estado_t;

/* Arranca el contador libre de TIM1 (la EXTI4 la configura MX_GPIO_Init). */
void hcsr04_init(TIM_HandleTypeDef *htim);

/* Genera el pulso de 10 us en TRIG e inicia una medicion. */
void hcsr04_disparar(void);

/* Consulta no bloqueante. Con HCSR04_LISTO devuelve la distancia en cm;
 * con HCSR04_SIN_ECO devuelve HCSR04_SIN_ECO_CM. */
hcsr04_estado_t hcsr04_consultar(uint32_t *distancia_cm);

/* Espera activa de 'us' microsegundos con el contador libre de TIM1.
 * Valida solo despues de hcsr04_init(). */
void hcsr04_esperar_us(uint16_t us);

/* Llamar desde HAL_GPIO_EXTI_Callback (PB4). Solo anota el tiempo del flanco. */
void hcsr04_eco_isr(void);

#endif /* HCSR04_H */
