/* .------------------------------------------------------------------------.
 * | @file   reloj.h                                           ( o_o) 12:00 |
 * |                                                                        |
 * | @brief  Hora del dia con el RTC interno del STM32F401 y el cristal LSE |
 * |         de 32.768 kHz (PC14/PC15). Si el LSE no arranca, sigue con un  |
 * |         reloj por software sobre SysTick.                              |
 * '------------------------------------------------------------------------' */
#ifndef RELOJ_H
#define RELOJ_H

#include "main.h"
#include <stdbool.h>

typedef enum
{
  RELOJ_SOFTWARE = 0,   /* reloj por software (aun no se intento el RTC)    */
  RELOJ_ARRANCANDO,     /* esperando a que oscile el LSE (hasta ~2 s)        */
  RELOJ_RTC,            /* la hora la lleva el RTC                           */
  RELOJ_SIN_LSE         /* el LSE no arranco: queda el reloj por software    */
} reloj_fuente_t;

/* Llamar una vez al arrancar. No bloquea: solo enciende el LSE. Si el RTC ya
 * venia contando (reset o pila en VBAT) lo usa de inmediato. */
void reloj_init(void);

/* Llamar en el lazo principal: pasa al RTC cuando el LSE queda listo. */
void reloj_atender(void);

/* Ajusta la hora (segundos del dia, 0..86399). */
void reloj_ajustar(uint32_t segundos_del_dia);

/* Segundos del dia actuales (0..86399). */
uint32_t reloj_segundos(void);

/* Escribe la hora como "HH:MM:SS" (dst de al menos 9 bytes). */
void reloj_texto(char *dst);

/* true si la hora ya fue ajustada con HORA (con el RTC sobrevive al reset). */
bool reloj_ajustada(void);

reloj_fuente_t reloj_fuente(void);
const char    *reloj_fuente_texto(void);

#endif /* RELOJ_H */
