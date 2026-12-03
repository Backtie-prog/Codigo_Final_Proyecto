/* .------------------------------------------------------------------------.
 * | @file   fc51.c                                                 (o)~~~> |
 * |                                                                        |
 * | @brief  Sensor infrarrojo FC-51 en PB14 (activo en bajo: 0 = objeto).  |
 * '------------------------------------------------------------------------' */
#include "fc51.h"

/* ~~ Estado ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */
static volatile uint32_t fc51_flancos = 0;

/* ~~ Interrupcion (EXTI14) ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */
void fc51_irq(void)
{
  fc51_flancos++;
}

/* ~~ API publica ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */
uint32_t fc51_tomar_cuenta(void)
{
  __disable_irq();
  uint32_t n = fc51_flancos;
  fc51_flancos = 0;
  __enable_irq();
  return n;
}

uint32_t fc51_cuenta(void)
{
  return fc51_flancos;                  /* leer 32 bits alineados es atomico en Cortex-M */
}
