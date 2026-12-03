/* .------------------------------------------------------------------------.
 * | @file   stepper.h                                          (@) (@) (@) |
 * |                                                                        |
 * | @brief  Tres motores 28BYJ-48 con ULN2003, medio paso (8 estados).     |
 * |         El tick de TIM3 (2 ms) llega por la libreria timer.            |
 * '------------------------------------------------------------------------' */
#ifndef STEPPER_H
#define STEPPER_H

#include "main.h"
#include <stdbool.h>

#define STEPPER_NUM_MOTORES   3U
#define STEPPER_MS_POR_PASO   2U       /* un medio paso cada 2 ms (los tres motores) */
#define STEPPER_TICK_US       500U     /* periodo de TIM3 (libreria timer)           */
#define STEPPER_MICROPASOS    4U       /* ticks por medio paso = micropasos de M1    */
#define STEPPER_SENTIDO       1        /* 1 = horario, -1 = antihorario */

/* Rampa: arranca y frena a 6 ms por medio paso durante estos medios pasos.
 * Un giro tarda pasos x STEPPER_MS_POR_PASO + hasta STEPPER_RAMPA_MS. */
#define STEPPER_RAMPA_PASOS   32U
#define STEPPER_RAMPA_MS      150U

/* Motor 1: 0 = medio paso por GPIO, igual que M2 y M3 (mas fuerza y Proteus
 * lo simula en tiempo real). 1 = micropasos por PWM en TIM5 (mas suave). */
#define STEPPER_M1_PWM        0
/* Con PWM: fuerza de 0 a 100 %. Menos fuerza = menos corriente y calor; si el
 * motor se salta pasos, subirla. */
#define STEPPER_M1_FUERZA     100.0f

_Static_assert(STEPPER_TICK_US * STEPPER_MICROPASOS == STEPPER_MS_POR_PASO * 1000U,
               "STEPPER_TICK_US x STEPPER_MICROPASOS debe dar STEPPER_MS_POR_PASO");

/* Apaga todas las bobinas.
 * Requisito: los 4 pines de cada motor deben estar en el mismo puerto. */
void stepper_init(void);

/* Gira 'pasos' medios pasos el motor 'motor' (0..2). Devuelve false si ya hay
 * un motor girando o los parametros no son validos. */
bool stepper_iniciar(uint8_t motor, uint32_t pasos);

bool stepper_ocupado(void);

/* Detiene el giro y apaga las bobinas de los tres motores. */
void stepper_detener(void);

/* Llamar desde TIMER_PROCEDIMIENTOS (libreria timer, TIM3 cada 0.5 ms). */
void stepper_tick_isr(void);

#endif /* STEPPER_H */
