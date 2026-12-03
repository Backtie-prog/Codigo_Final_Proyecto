/* .------------------------------------------------------------------------.
 * | @file   stepper.c                                          (@) (@) (@) |
 * |                                                                        |
 * | @brief  Tres motores 28BYJ-48 con ULN2003. Un medio paso cada 2 ms,    |
 * |         con rampa de 6 ms al arrancar y al frenar (ver abajo).         |
 * |                                                                        |
 * | Cada motor tiene sus 4 pines en un mismo puerto (M1 y M2 en GPIOA, M3  |
 * | en GPIOB), asi que un medio paso es UNA escritura atomica en BSRR. Las |
 * | tablas se calculan al compilar y viven en Flash.                       |
 * |                                                                        |
 * | Con STEPPER_M1_PWM = 1, M1 (PA0..PA3 = TIM5 CH1..CH4) va por PWM con   |
 * | la libreria PWM: 4 micropasos por medio paso con corriente seno/coseno |
 * | (mas suave y silencioso, pero menos fuerza y lento en Proteus).        |
 * |                                                                        |
 * | El tick llega por la libreria timer (TIMER_PROCEDIMIENTOS, TIM3 cada   |
 * | 0.5 ms) y dura pocos us: la LCD, que bloquea, nunca frena al motor.    |
 * '------------------------------------------------------------------------' */
#include "stepper.h"
#include "PWM.h"

/* ~~ Tablas BSRR (constantes, en Flash) ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */

/* Medio paso: bit0 = IN1 ... bit3 = IN4
 * IN1, IN1+IN2, IN2, IN2+IN3, IN3, IN3+IN4, IN4, IN4+IN1 */
#define ENCIENDE(s, a, b, c, d)  ((((s) & 1U) ? (a) : 0U) | (((s) & 2U) ? (b) : 0U) | \
                                  (((s) & 4U) ? (c) : 0U) | (((s) & 8U) ? (d) : 0U))
#define TODOS(a, b, c, d)        ((uint32_t)(a) | (b) | (c) | (d))
#define FASE(s, a, b, c, d)      (ENCIENDE(s, a, b, c, d) | \
                                  ((TODOS(a, b, c, d) & ~ENCIENDE(s, a, b, c, d)) << 16))
#define MOTOR(a, b, c, d)        { FASE(0x1, a, b, c, d), FASE(0x3, a, b, c, d), \
                                   FASE(0x2, a, b, c, d), FASE(0x6, a, b, c, d), \
                                   FASE(0x4, a, b, c, d), FASE(0xC, a, b, c, d), \
                                   FASE(0x8, a, b, c, d), FASE(0x9, a, b, c, d) }

/* BSRR de cada fase: pone en 1 las bobinas de la fase y en 0 las demas. */
static const uint32_t paso_bsrr[STEPPER_NUM_MOTORES][8] =
{
  MOTOR(M1_IN1_Pin, M1_IN2_Pin, M1_IN3_Pin, M1_IN4_Pin),
  MOTOR(M2_IN1_Pin, M2_IN2_Pin, M2_IN3_Pin, M2_IN4_Pin),
  MOTOR(M3_IN1_Pin, M3_IN2_Pin, M3_IN3_Pin, M3_IN4_Pin),
};

/* BSRR que apaga las 4 bobinas de cada motor. */
static const uint32_t apagado[STEPPER_NUM_MOTORES] =
{
  TODOS(M1_IN1_Pin, M1_IN2_Pin, M1_IN3_Pin, M1_IN4_Pin) << 16,
  TODOS(M2_IN1_Pin, M2_IN2_Pin, M2_IN3_Pin, M2_IN4_Pin) << 16,
  TODOS(M3_IN1_Pin, M3_IN2_Pin, M3_IN3_Pin, M3_IN4_Pin) << 16,
};

static GPIO_TypeDef *const puerto[STEPPER_NUM_MOTORES] =
{
  M1_IN1_GPIO_Port, M2_IN1_GPIO_Port, M3_IN1_GPIO_Port
};

/* true si el motor 'm' avanza por la tabla BSRR (M1 solo sin PWM). */
#define POR_GPIO(m)   ((m) != 0U || STEPPER_M1_PWM == 0)

#if STEPPER_M1_PWM
/* ~~ Micropasos de M1 por PWM ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */

/* cos(k * 11.25 grados), k = 0..8: un cuarto de vuelta electrica en 8 partes.
 * 32 micropasos = una vuelta electrica = 8 medios pasos. */
static const float coseno[9] =
{
  1.00000f, 0.98079f, 0.92388f, 0.83147f, 0.70711f, 0.55557f, 0.38268f, 0.19509f, 0.00000f
};

static float cos32(uint32_t q)
{
  q &= 31U;
  if (q <= 8U)  return  coseno[q];
  if (q <= 16U) return -coseno[16U - q];
  if (q <= 24U) return -coseno[q - 16U];
  return coseno[32U - q];
}

static float positivo(float x) { return (x > 0.0f) ? x : 0.0f; }

/* Corriente de cada bobina en el micropaso 'q' (0..31). q = 4 x fase del
 * medio paso, asi que q = 0 es IN1 sola, q = 4 es IN1+IN2, etc. (igual que
 * la tabla BSRR). Canales: CH4 = IN1, CH3 = IN2, CH2 = IN3, CH1 = IN4. */
static void m1_bobinas(uint32_t q)
{
  float c = cos32(q), s = cos32(q + 24U);              /* sen(t) = cos(t - 90) */
  PWM_valor((uint32_t *)&PWM4, positivo(c)  * STEPPER_M1_FUERZA);   /* IN1 = A  */
  PWM_valor((uint32_t *)&PWM3, positivo(s)  * STEPPER_M1_FUERZA);   /* IN2 = B  */
  PWM_valor((uint32_t *)&PWM2, positivo(-c) * STEPPER_M1_FUERZA);   /* IN3 = A' */
  PWM_valor((uint32_t *)&PWM1, positivo(-s) * STEPPER_M1_FUERZA);   /* IN4 = B' */
}

static void m1_apagar(void)
{
  PWM_valor((uint32_t *)&PWM1, 0.0f);
  PWM_valor((uint32_t *)&PWM2, 0.0f);
  PWM_valor((uint32_t *)&PWM3, 0.0f);
  PWM_valor((uint32_t *)&PWM4, 0.0f);
}

static uint8_t m1_micro = 0;                           /* micropaso de M1 (0..31)       */
static uint8_t m1_sub   = 0;                           /* micropasos en este medio paso */
#endif

/* ~~ Rampa de arranque y frenado ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */
/* A 500 medios pasos/s el 28BYJ-48 esta cerca de su frecuencia maxima de
 * arranque: sin carga gira, pero con la rueda dosificadora solo vibra y
 * zumba. Por eso arranca a 6 ms por medio paso, acelera hasta 2 ms en
 * STEPPER_RAMPA_PASOS medios pasos y frena igual antes de detenerse. */
#define PERIODO_MIN   STEPPER_MICROPASOS          /* ticks por medio paso: 2 ms */
#define PERIODO_MAX   (3U * STEPPER_MICROPASOS)   /*                       6 ms */

static uint8_t periodo_rampa(uint32_t hechos, uint32_t restantes)
{
  uint32_t borde = (hechos < restantes) ? hechos : restantes;   /* al extremo mas cercano */
  if (borde >= STEPPER_RAMPA_PASOS) return PERIODO_MIN;
  return (uint8_t)(PERIODO_MAX - (PERIODO_MAX - PERIODO_MIN) * borde / STEPPER_RAMPA_PASOS);
}

/* ~~ Estado ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */
static volatile bool     paso_activo = false;
static volatile uint8_t  paso_motor = 0;
static volatile uint32_t paso_restantes = 0;
static uint32_t paso_hechos = 0;                       /* medios pasos ya dados        */
static uint8_t  paso_fase[STEPPER_NUM_MOTORES];        /* fase de cada motor (0..7)    */
static uint8_t  periodo = PERIODO_MAX;                 /* ticks de este medio paso     */
static uint8_t  sub_tick = 0;                          /* ticks dentro del medio paso  */

/* ~~ Internas ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */
static void apagar_todas(void)
{
#if STEPPER_M1_PWM
  m1_apagar();
#endif
  for (uint8_t m = 0; m < STEPPER_NUM_MOTORES; m++)
  {
    if (POR_GPIO(m)) puerto[m]->BSRR = apagado[m];
  }
}

/* ~~ API publica ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */
void stepper_init(void)
{
  /* Un motor repartido en dos puertos no cabe en una sola escritura BSRR.
   * Son constantes: el compilador resuelve la comparacion y no genera codigo
   * salvo que alguien cambie un pin de puerto en CubeMX. */
  if (M1_IN2_GPIO_Port != puerto[0] || M1_IN3_GPIO_Port != puerto[0] || M1_IN4_GPIO_Port != puerto[0] ||
      M2_IN2_GPIO_Port != puerto[1] || M2_IN3_GPIO_Port != puerto[1] || M2_IN4_GPIO_Port != puerto[1] ||
      M3_IN2_GPIO_Port != puerto[2] || M3_IN3_GPIO_Port != puerto[2] || M3_IN4_GPIO_Port != puerto[2])
  {
    Error_Handler();
  }

#if STEPPER_M1_PWM
  /* Libreria PWM: arranca los 4 canales de TIM5 (MX_TIM5_Init ya lo configuro). */
  PWM_init(&PWMT, PWM1_CH);
  PWM_init(&PWMT, PWM2_CH);
  PWM_init(&PWMT, PWM3_CH);
  PWM_init(&PWMT, PWM4_CH);
#else
  /* CubeMX deja PA0..PA3 como salidas de TIM5: aqui pasan a GPIO, como M2/M3. */
  GPIO_InitTypeDef gpio = { 0 };
  gpio.Pin   = M1_IN1_Pin | M1_IN2_Pin | M1_IN3_Pin | M1_IN4_Pin;
  gpio.Mode  = GPIO_MODE_OUTPUT_PP;
  gpio.Pull  = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  puerto[0]->BSRR = apagado[0];             /* en bajo antes de ser salida */
  HAL_GPIO_Init(puerto[0], &gpio);
#endif
  apagar_todas();
}

bool stepper_iniciar(uint8_t motor, uint32_t pasos)
{
  uint32_t primask = __get_PRIMASK();
  __disable_irq();
  if (paso_activo || motor >= STEPPER_NUM_MOTORES || pasos == 0U)
  {
    __set_PRIMASK(primask);
    return false;
  }

  apagar_todas();
  paso_motor     = motor;
  paso_restantes = pasos;
  paso_hechos    = 0;
  periodo        = periodo_rampa(0, pasos);
  sub_tick       = 0;
#if STEPPER_M1_PWM
  m1_sub         = 0;
#endif
  paso_activo    = true;       /* el proximo tick de TIM3 empieza a girar */
  __set_PRIMASK(primask);
  return true;
}

bool stepper_ocupado(void)
{
  return paso_activo;
}

void stepper_detener(void)
{
  uint32_t primask = __get_PRIMASK();
  __disable_irq();
  paso_activo = false;
  paso_restantes = 0U;
  apagar_todas();
  __set_PRIMASK(primask);
}

/* ~~ Interrupcion (TIM3 cada 0.5 ms, via TIMER_PROCEDIMIENTOS) ~~~~~~~~~~ */
void stepper_tick_isr(void)
{
  if (!paso_activo) return;

  uint8_t m = paso_motor;

  if (paso_restantes == 0U)
  {
    /* Sostener el ultimo paso 2 ms (el rotor se asienta) y apagar bobinas:
     * el 28BYJ-48 no necesita corriente para quedarse quieto y asi no se
     * calienta ni gasta los ~200 mA del ULN2003 en reposo. */
    if (++sub_tick >= STEPPER_MICROPASOS) { apagar_todas(); paso_activo = false; }
    return;
  }

#if STEPPER_M1_PWM
  /* M1: 4 micropasos repartidos en el medio paso (ticks 0, p/4, p/2, 3p/4). */
  if (m == 0U && sub_tick == (uint8_t)((m1_sub * periodo) / STEPPER_MICROPASOS))
  {
    m1_micro = (uint8_t)((m1_micro + STEPPER_SENTIDO) & 31);
    m1_bobinas(m1_micro);
    m1_sub++;
  }
#endif
  if (++sub_tick < periodo) return;

  /* Fin del medio paso: la fase nueva sale en una sola escritura BSRR. */
  sub_tick = 0;
#if STEPPER_M1_PWM
  m1_sub   = 0;
#endif
  if (POR_GPIO(m))
  {
    paso_fase[m] = (uint8_t)((paso_fase[m] + STEPPER_SENTIDO) & 0x7U);
    puerto[m]->BSRR = paso_bsrr[m][paso_fase[m]];
  }
  paso_restantes--;
  paso_hechos++;
  periodo = periodo_rampa(paso_hechos, paso_restantes);
}
