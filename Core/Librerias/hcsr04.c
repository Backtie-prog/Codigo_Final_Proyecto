/* .------------------------------------------------------------------------.
 * | @file   hcsr04.c                                             [o o] ))) |
 * |                                                                        |
 * | @brief  Sensor ultrasonico HC-SR04: Echo en PB4 por EXTI4.             |
 * |                                                                        |
 * | TIM1 corre libre a 1 MHz con contador de 16 bits (desborda cada 65.5   |
 * | ms). La EXTI4 salta en ambos flancos del Echo y lee el contador: en    |
 * | la subida guarda el tiempo inicial y en la bajada calcula el ancho.    |
 * | La latencia de la interrupcion es igual en los dos flancos, asi que    |
 * | se cancela. La resta en uint16_t aguanta un desborde del contador y el |
 * | eco nunca supera ~38 ms.                                               |
 * '------------------------------------------------------------------------' */
#include "hcsr04.h"

#define FASE_LIBRE        0U
#define FASE_ESPERA_SUBE  1U
#define FASE_ESPERA_BAJA  2U
#define FASE_LISTO        3U

#define ECO_MIN_US  (2U * HCSR04_US_POR_CM)   /* < 2 cm se descarta como ruido */

/* ~~ Estado ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */
static TIM_HandleTypeDef *us_tim;
static volatile uint8_t  us_fase = FASE_LIBRE;
static volatile uint16_t us_inicio;
static volatile uint16_t us_ancho;
static uint32_t us_t_disparo;

/* ~~ API publica ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */
void hcsr04_init(TIM_HandleTypeDef *htim)
{
  us_tim = htim;
  HAL_GPIO_WritePin(TRIG_GPIO_Port, TRIG_Pin, GPIO_PIN_RESET);
  HAL_TIM_Base_Start(us_tim);
}

void hcsr04_disparar(void)
{
  us_fase = FASE_ESPERA_SUBE;
  us_t_disparo = HAL_GetTick();

  /* Pulso de 10 us (11 cuentas para no quedarse corto). */
  TRIG_GPIO_Port->BSRR = TRIG_Pin;
  hcsr04_esperar_us(11U);
  TRIG_GPIO_Port->BSRR = (uint32_t)TRIG_Pin << 16;
}

void hcsr04_esperar_us(uint16_t us)
{
  /* TIM1 corre libre a 1 MHz: la resta en uint16_t aguanta el desborde. */
  uint16_t t0 = (uint16_t)__HAL_TIM_GET_COUNTER(us_tim);
  while ((uint16_t)((uint16_t)__HAL_TIM_GET_COUNTER(us_tim) - t0) < us) { }
}

hcsr04_estado_t hcsr04_consultar(uint32_t *distancia_cm)
{
  uint8_t fase = us_fase;

  if (fase == FASE_LISTO)
  {
    uint32_t ancho = us_ancho;
    us_fase = FASE_LIBRE;
    if (ancho < ECO_MIN_US)
    {
      *distancia_cm = HCSR04_SIN_ECO_CM;
      return HCSR04_SIN_ECO;
    }
    *distancia_cm = ancho / HCSR04_US_POR_CM;
    return HCSR04_LISTO;
  }
  if (fase == FASE_LIBRE) return HCSR04_LIBRE;

  if ((HAL_GetTick() - us_t_disparo) >= HCSR04_TIMEOUT_MS)
  {
    /* Sin objeto el HC-SR04 mantiene Echo en alto ~38 ms; ese flanco tardio
     * se ignora porque la fase vuelve a LIBRE. */
    us_fase = FASE_LIBRE;
    *distancia_cm = HCSR04_SIN_ECO_CM;
    return HCSR04_SIN_ECO;
  }
  return HCSR04_OCUPADO;
}

/* ~~ Interrupcion (EXTI4, Echo en PB4) ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */
void hcsr04_eco_isr(void)
{
  uint16_t valor = (uint16_t)__HAL_TIM_GET_COUNTER(us_tim);   /* lo primero: el tiempo */

  /* La EXTI salta en ambos flancos: el nivel actual del pin indica cual fue. */
  if ((ECHO_GPIO_Port->IDR & ECHO_Pin) != 0U)
  {
    if (us_fase == FASE_ESPERA_SUBE)
    {
      us_inicio = valor;
      us_fase = FASE_ESPERA_BAJA;
    }
  }
  else if (us_fase == FASE_ESPERA_BAJA)
  {
    us_ancho = (uint16_t)(valor - us_inicio);
    us_fase = FASE_LISTO;
  }
}
