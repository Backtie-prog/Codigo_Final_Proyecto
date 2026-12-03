/* .------------------------------------------------------------------------.
 * | @file   reloj.c                                           ( o_o) 12:00 |
 * |                                                                        |
 * | @brief  Hora del dia con el RTC interno del STM32F401 y el cristal LSE |
 * |         de 32.768 kHz de la Black Pill (PC14/PC15).                    |
 * |                                                                        |
 * | Arranque sin bloquear: el LSE tarda hasta ~2 s en oscilar, asi que     |
 * | reloj_atender() lo vigila desde el lazo. Mientras tanto (o si nunca    |
 * | arranca, como en Proteus) la hora sigue con un reloj por software      |
 * | sobre SysTick; cuando el LSE queda listo, el RTC se programa con la    |
 * | hora que lleve el reloj por software.                                  |
 * |                                                                        |
 * | Con pila en VBAT el RTC sigue contando con la placa apagada; sin pila  |
 * | sobrevive a los reset (boton NRST, depurador) pero no a un corte de    |
 * | energia. El registro de respaldo BKP0R recuerda si ya se ajusto HORA.  |
 * |                                                                        |
 * | Se maneja por registros (sin el modulo HAL RTC ni el .ioc) para que    |
 * | un LSE que no arranca nunca detenga el programa en Error_Handler().    |
 * '------------------------------------------------------------------------' */
#include "reloj.h"
#include "texto.h"

#define SEG_POR_DIA      86400UL
#define MS_POR_DIA       (SEG_POR_DIA * 1000UL)
#define LSE_ESPERA_MS    5000U            /* tiempo maximo para que oscile el LSE */
#define INITF_ESPERA_MS  10U              /* entrar en modo init tarda ~61 us     */
#define MARCA_AJUSTADA   0x534D4454UL     /* "SMDT" en BKP0R = hora ya ajustada   */
#define RTCSEL_LSE       RCC_BDCR_RTCSEL_0

/* ~~ Estado ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */
static reloj_fuente_t fuente = RELOJ_SOFTWARE;
static uint32_t t_lse;                    /* instante en que se encendio el LSE */
static uint32_t base_s, base_ms;          /* reloj por software: hora base_s en base_ms */
static bool     ajustada_sw = false;

/* ~~ Internas ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */
static uint32_t a_bcd(uint32_t v)  { return ((v / 10U) << 4) | (v % 10U); }
static uint32_t de_bcd(uint32_t b) { return (b >> 4) * 10U + (b & 0xFU); }

/* Segundos del dia -> formato del registro RTC_TR (BCD, 24 h). */
static uint32_t a_tr(uint32_t s)
{
  return (a_bcd(s / 3600U) << 16) | (a_bcd((s / 60U) % 60U) << 8) | a_bcd(s % 60U);
}

static uint32_t sw_segundos(void)
{
  uint32_t ahora = HAL_GetTick();
  /* Base a menos de un dia: la resta sigue valida aunque HAL_GetTick desborde. */
  while ((ahora - base_ms) >= MS_POR_DIA) base_ms += MS_POR_DIA;
  return (base_s + (ahora - base_ms) / 1000UL) % SEG_POR_DIA;
}

static void rtc_desbloquear(void) { RTC->WPR = 0xCAU; RTC->WPR = 0x53U; }
static void rtc_bloquear(void)    { RTC->WPR = 0xFFU; }

/* Detiene el calendario para poder escribirlo. false si el RTC no responde. */
static bool rtc_entrar_init(void)
{
  rtc_desbloquear();
  RTC->ISR = 0xFFFFFFFFU;                 /* pone INIT sin borrar banderas (como la HAL) */
  uint32_t t0 = HAL_GetTick();
  while ((RTC->ISR & RTC_ISR_INITF) == 0U)
  {
    if ((HAL_GetTick() - t0) > INITF_ESPERA_MS)
    {
      rtc_bloquear();
      return false;
    }
  }
  return true;
}

static void rtc_salir_init(void)
{
  RTC->ISR &= ~RTC_ISR_INIT;
  rtc_bloquear();
}

/* Primera configuracion, con el LSE ya oscilando. */
static void rtc_configurar(void)
{
  RCC->BDCR |= RTCSEL_LSE;                /* RTCCLK = LSE (solo se escribe una vez) */
  RCC->BDCR |= RCC_BDCR_RTCEN;
  if (!rtc_entrar_init())
  {
    fuente = RELOJ_SIN_LSE;
    return;
  }
  RTC->CR   = RTC_CR_BYPSHAD;             /* 24 h y lectura directa del contador    */
  RTC->PRER = 255U;                       /* 32768 / (127+1) / (255+1) = 1 Hz        */
  RTC->PRER |= 127U << 16;                /* dos escrituras, como pide el manual     */
  RTC->DR   = 0x00268101U;                /* 01/01/2026 jueves (la fecha no se usa)  */
  RTC->TR   = a_tr(sw_segundos());        /* continua con la hora que ya llevaba     */
  rtc_salir_init();

  RTC->BKP0R = ajustada_sw ? MARCA_AJUSTADA : 0U;
  fuente = RELOJ_RTC;
}

/* ~~ API publica ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */
void reloj_init(void)
{
  __HAL_RCC_PWR_CLK_ENABLE();
  PWR->CR |= PWR_CR_DBP;                  /* permite escribir el dominio de respaldo */

  uint32_t bdcr = RCC->BDCR;
  if ((bdcr & RCC_BDCR_RTCEN) && (bdcr & RCC_BDCR_LSERDY) && (bdcr & RCC_BDCR_RTCSEL) == RTCSEL_LSE)
  {
    /* El RTC ya venia contando: solo asegurar la lectura directa. */
    rtc_desbloquear();
    RTC->CR |= RTC_CR_BYPSHAD;
    rtc_bloquear();
    fuente = RELOJ_RTC;
    return;
  }

  if ((bdcr & RCC_BDCR_RTCSEL) != 0U && (bdcr & RCC_BDCR_RTCSEL) != RTCSEL_LSE)
  {
    /* Otra fuente elegida antes: RTCSEL solo cambia reiniciando el dominio. */
    RCC->BDCR |= RCC_BDCR_BDRST;
    RCC->BDCR &= ~RCC_BDCR_BDRST;
  }
#ifdef RCC_BDCR_LSEMOD                    /* F411: alto consumo, arranque mas fiable; */
  RCC->BDCR |= RCC_BDCR_LSEMOD;           /* el F401 no tiene este modo               */
#endif
  RCC->BDCR |= RCC_BDCR_LSEON;
  t_lse  = HAL_GetTick();
  fuente = RELOJ_ARRANCANDO;
}

void reloj_atender(void)
{
  if (fuente != RELOJ_ARRANCANDO) return;

  if (RCC->BDCR & RCC_BDCR_LSERDY)
  {
    rtc_configurar();
  }
  else if ((HAL_GetTick() - t_lse) >= LSE_ESPERA_MS)
  {
    RCC->BDCR &= ~RCC_BDCR_LSEON;         /* no hay cristal: seguir por software */
    fuente = RELOJ_SIN_LSE;
  }
}

void reloj_ajustar(uint32_t segundos_del_dia)
{
  base_s      = segundos_del_dia % SEG_POR_DIA;
  base_ms     = HAL_GetTick();
  ajustada_sw = true;

  if (fuente == RELOJ_RTC && rtc_entrar_init())
  {
    RTC->TR = a_tr(base_s);
    rtc_salir_init();
    RTC->BKP0R = MARCA_AJUSTADA;
  }
}

uint32_t reloj_segundos(void)
{
  if (fuente != RELOJ_RTC) return sw_segundos();

  /* Sin registros sombra (BYPSHAD) se lee hasta obtener dos lecturas iguales. */
  uint32_t tr = RTC->TR, otra;
  while ((otra = RTC->TR) != tr) tr = otra;
  return de_bcd((tr >> 16) & 0x3FU) * 3600U + de_bcd((tr >> 8) & 0x7FU) * 60U + de_bcd(tr & 0x7FU);
}

void reloj_texto(char *dst)
{
  uint32_t s = reloj_segundos();
  txt_formato(dst, 9, "%02u:%02u:%02u", s / 3600U, (s / 60U) % 60U, s % 60U);
}

bool reloj_ajustada(void)
{
  return (fuente == RELOJ_RTC) ? (RTC->BKP0R == MARCA_AJUSTADA) : ajustada_sw;
}

reloj_fuente_t reloj_fuente(void)
{
  return fuente;
}

const char *reloj_fuente_texto(void)
{
  static const char *const texto[] = { "software", "software, LSE arrancando", "RTC", "software, sin LSE" };
  return texto[fuente];
}
