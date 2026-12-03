/* .------------------------------------------------------------------------.
 * | @file   fc51.h                                                 (o)~~~> |
 * |                                                                        |
 * | @brief  Sensor infrarrojo FC-51 en PB14 (activo en bajo: 0 = objeto).  |
 * '------------------------------------------------------------------------' */
#ifndef FC51_H
#define FC51_H

#include "main.h"
#include <stdbool.h>

/* Lectura por nivel: true si hay un objeto frente al sensor (linea obstruida). */
static inline bool fc51_obstruido(void)
{
  return (FC51_GPIO_Port->IDR & FC51_Pin) == 0U;
}

/* Llamar desde HAL_GPIO_EXTI_Callback (PB14). Solo cuenta flancos. */
void fc51_irq(void);

/* Devuelve los flancos contados desde la ultima llamada y reinicia la cuenta.
 * Es informativo: la logica de dispensacion no depende de este valor. */
uint32_t fc51_tomar_cuenta(void);

/* Flancos contados hasta ahora, sin reiniciar la cuenta (comando SENSORES). */
uint32_t fc51_cuenta(void);

#endif /* FC51_H */
