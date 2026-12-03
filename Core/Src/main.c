/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* PRUEBA COMPLETA SmartDose: 3 motores + HC-SR04 + FC-51 + LCD I2C + RTC + puerto serie,
 * todo funcionando a la vez. La LCD muestra las DOSIS.
 * Puerto serie: USART1 (PA9 TX, PA10 RX) 9600 8N1 -> HC-06 o puerto virtual del ST-Link.
 * Comandos (terminan con Enter):
 *   D                 DOSIS de M1, M2 y M3, uno tras otro (una vuelta cada uno)
 *   M1, M2, M3        dosis de un solo motor   M1-        una vuelta antihoraria
 *   M2 1024, M3 -512  medios pasos (4096 = 1 vuelta)
 *   A  prueba de motores uno a uno: M1, M2, M3, cada uno ida y vuelta
 *   S  parar todo     V1 / V0  lento / normal     L  lecturas continuas si/no
 *   E  estado         ?  ayuda
 * Sensores, LCD, RTC y puerto serie funcionan todos a la vez; los MOTORES giran de
 * uno en uno: cada movimiento entra en una cola y espera a que el anterior termine.
 * Al encender entrega una dosis de prueba: M1, luego M2, luego M3.
 * Pantalla: "SMARTDOSE" durante el primer minuto; despues "DOSIS 1", "DOSIS 2" y
 * "DOSIS 3", cambiando cada 30 s. La fila 2 muestra dosis, distancia y FC-51. */
#define USAR_IWDG          0 /* 1 = watchdog de ~2 s, como en el firmware final  */
#define DOSIS_AL_ARRANCAR  1 /* 1 = al encender, una dosis en M1, M2 y M3 (uno a uno) */
#define COLA_TAM          16 /* movimientos de motor en espera                   */
#define SMARTDOSE_MS    60000U /* tiempo con el nombre SMARTDOSE en la pantalla   */
#define DOSIS_CADA_MS   30000U /* cada cuanto cambia DOSIS 1 -> DOSIS 2 -> DOSIS 3 */
#define PANTALLA_DISPENSA  0 /* 1 = al mostrar "DOSIS N", el motor N entrega la dosis */
#define VUELTA        4096   /* medios pasos por vuelta del 28BYJ-48             */
#define RAMPA_PASOS   16U    /* cada 16 medios pasos se baja 0.5 ms              */
#define ECO_MAX_US    25000U /* > 25 ms = fuera de rango (~4.3 m)                */
#define PERIODO_ECO   100U   /* ms entre disparos del HC-SR04                    */
#define PERIODO_INFO  500U   /* ms entre lineas de lecturas y refresco de la LCD */
#define RTC_MARCA     0x5D0CU
#define RX_TAM        32
#define LINEA_TAM     32

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
TIM_HandleTypeDef htim1;
TIM_HandleTypeDef htim3;
TIM_HandleTypeDef htim5;

UART_HandleTypeDef huart1;
DMA_HandleTypeDef hdma_usart1_rx;

/* USER CODE BEGIN PV */
/* Motores (indice 0 = motor 1) */
static volatile uint32_t m_faltan[3], m_hechos[3];
static volatile uint16_t m_ticks[3], m_periodo[3];
static volatile uint8_t  m_fase[3], m_apagar[3];
static volatile int8_t   m_dir[3];
static volatile uint16_t per_min = 4U;    /* 2 ms por medio paso  */
static volatile uint16_t per_arr = 12U;   /* 6 ms al arrancar     */
static uint32_t m_total[3], m_t0[3], m_fc0[3];
/* HC-SR04 */
static volatile uint16_t eco_t0 = 0, eco_us = 0;
static volatile uint8_t  eco_listo = 0;
/* FC-51 */
static volatile uint32_t fc_eventos = 0, fc_ultimo_ms = 0;
/* Puerto serie: el DMA deja cada trama en rx_dma; la ISR la pasa a un anillo */
static uint8_t  rx_dma[RX_TAM];
static uint8_t  anillo[128];
static volatile uint8_t ani_in = 0, ani_out = 0;
/* Estado general */
static uint8_t  lcd_dir = 0;               /* 0x27 / 0x3F, 0 = sin LCD */
static uint8_t  lecturas_on = 1;
/* Cola de movimientos: los motores giran de uno en uno */
static int8_t   cola_m[COLA_TAM];
static int32_t  cola_p[COLA_TAM];
static uint8_t  cola_ini = 0, cola_n = 0;
static uint32_t dosis[3];                  /* dosis completas entregadas por cada motor */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_TIM1_Init(void);
static void MX_TIM3_Init(void);
static void MX_TIM5_Init(void);
static void MX_USART1_UART_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/* ======================= utilidades ======================= */
static void bt(const char *s)
{
  HAL_UART_Transmit(&huart1, (uint8_t *)s, (uint16_t)strlen(s), 200);
}

static void us(uint16_t t)                  /* espera en us con TIM1 (1 MHz) */
{
  uint16_t t0 = (uint16_t)TIM1->CNT;
  while ((uint16_t)(TIM1->CNT - t0) < t) { }
}

/* ======================= puerto serie ======================= */
static void rx_armar(void)
{
  HAL_UARTEx_ReceiveToIdle_DMA(&huart1, rx_dma, RX_TAM);
  __HAL_DMA_DISABLE_IT(huart1.hdmarx, DMA_IT_HT);
}

static int rx_leer(void)                    /* -1 si no hay bytes */
{
  if (ani_in == ani_out) return -1;
  uint8_t c = anillo[ani_out];
  ani_out = (uint8_t)((ani_out + 1U) % sizeof anillo);
  return c;
}

static void ayuda(void)
{
  bt("Comandos (con Enter):\r\n"
     "  D             DOSIS de M1, M2 y M3, uno tras otro\r\n"
     "  M1 M2 M3      dosis de un motor       M1-   una vuelta antihoraria\r\n"
     "  M2 1024       medios pasos (4096 = 1 vuelta, negativo = antihorario)\r\n"
     "  A  prueba uno a uno (ida y vuelta)   S  parar todo   V1/V0  lento/normal\r\n"
     "  L  lecturas continuas si/no       E  estado       ?  ayuda\r\n");
}

/* ======================= I2C por software + LCD ======================= */
#define SCL_H()   (GPIOB->BSRR = GPIO_PIN_12)
#define SCL_L()   (GPIOB->BSRR = (uint32_t)GPIO_PIN_12 << 16)
#define SDA_H()   (GPIOB->BSRR = GPIO_PIN_13)
#define SDA_L()   (GPIOB->BSRR = (uint32_t)GPIO_PIN_13 << 16)
#define SDA_LEE() ((GPIOB->IDR & GPIO_PIN_13) != 0U)
#define LCD_RS 0x01U
#define LCD_E  0x04U
#define LCD_BL 0x08U

static void i2c_inicio(void) { SDA_H(); SCL_H(); us(5); SDA_L(); us(5); SCL_L(); us(5); }
static void i2c_fin(void)    { SDA_L(); us(5); SCL_H(); us(5); SDA_H(); us(5); }
static uint8_t i2c_byte(uint8_t b)
{
  for (int i = 0; i < 8; i++)
  {
    if (b & 0x80U) SDA_H(); else SDA_L();
    b <<= 1;
    us(5); SCL_H(); us(5); SCL_L();
  }
  SDA_H(); us(5); SCL_H(); us(3);
  uint8_t ack = !SDA_LEE();
  us(2); SCL_L(); us(5);
  return ack;
}
static uint8_t i2c_ping(uint8_t d) { i2c_inicio(); uint8_t a = i2c_byte((uint8_t)(d << 1)); i2c_fin(); return a; }
static void pcf_escribir(uint8_t v)  { i2c_inicio(); if (i2c_byte((uint8_t)(lcd_dir << 1))) i2c_byte(v); i2c_fin(); }
static void lcd_nibble(uint8_t nib, uint8_t rs)
{
  uint8_t v = (uint8_t)((nib << 4) | LCD_BL | rs);
  pcf_escribir(v | LCD_E); us(1); pcf_escribir(v); us(50);
}
static void lcd_byte(uint8_t b, uint8_t rs) { lcd_nibble(b >> 4, rs); lcd_nibble(b & 0x0FU, rs); }
static void lcd_cmd(uint8_t c)              { lcd_byte(c, 0); if (c <= 0x03U) HAL_Delay(2); }
static void lcd_init(void)
{
  HAL_Delay(50);
  lcd_nibble(0x03, 0); HAL_Delay(5);
  lcd_nibble(0x03, 0); us(150);
  lcd_nibble(0x03, 0); us(150);
  lcd_nibble(0x02, 0); us(150);
  lcd_cmd(0x28); lcd_cmd(0x08); lcd_cmd(0x01); lcd_cmd(0x06); lcd_cmd(0x0C);
}
static void lcd_fila(uint8_t fila, const char *s)   /* 16 columnas, rellena con espacios */
{
  lcd_cmd(fila ? 0xC0U : 0x80U);
  for (int i = 0; i < 16; i++) lcd_byte((uint8_t)(*s ? *s++ : ' '), LCD_RS);
}

/* ======================= HC-SR04 ======================= */
static void hcsr04_disparar(void)
{
  eco_listo = 0;
  HAL_GPIO_WritePin(TRIG_GPIO_Port, TRIG_Pin, GPIO_PIN_SET);
  us(10);
  HAL_GPIO_WritePin(TRIG_GPIO_Port, TRIG_Pin, GPIO_PIN_RESET);
}

/* ======================= motores ======================= */
/* Pines IN1..IN4 de cada motor tomados de las etiquetas del .ioc (main.h):
 * si cambias una etiqueta en CubeMX, el codigo la sigue sin tocar nada aqui. */
static GPIO_TypeDef *const m_puerto[3][4] = {
  { M1_IN1_GPIO_Port, M1_IN2_GPIO_Port, M1_IN3_GPIO_Port, M1_IN4_GPIO_Port },
  { M2_IN1_GPIO_Port, M2_IN2_GPIO_Port, M2_IN3_GPIO_Port, M2_IN4_GPIO_Port },
  { M3_IN1_GPIO_Port, M3_IN2_GPIO_Port, M3_IN3_GPIO_Port, M3_IN4_GPIO_Port },
};
static const uint16_t m_pin[3][4] = {
  { M1_IN1_Pin, M1_IN2_Pin, M1_IN3_Pin, M1_IN4_Pin },
  { M2_IN1_Pin, M2_IN2_Pin, M2_IN3_Pin, M2_IN4_Pin },
  { M3_IN1_Pin, M3_IN2_Pin, M3_IN3_Pin, M3_IN4_Pin },
};
/* Medio paso: IN1, IN1+IN2, IN2, IN2+IN3, IN3, IN3+IN4, IN4, IN4+IN1 (bit0 = IN1) */
static const uint8_t medio_paso[8] = { 0x1, 0x3, 0x2, 0x6, 0x4, 0xC, 0x8, 0x9 };

static void m_bobinas(int m, uint8_t patron)
{
  for (int i = 0; i < 4; i++)
    m_puerto[m][i]->BSRR = ((patron >> i) & 1U) ? m_pin[m][i] : ((uint32_t)m_pin[m][i] << 16);
}

/* El .ioc deja PA0-PA3 en TIM5 (funcion alternativa): el motor 1 se mueve como GPIO */
static void m1_a_gpio(void)
{
  GPIO_InitTypeDef g = {0};
  const uint16_t pines = M1_IN1_Pin | M1_IN2_Pin | M1_IN3_Pin | M1_IN4_Pin;  /* los 4 en GPIOA */
  HAL_GPIO_WritePin(M1_IN1_GPIO_Port, pines, GPIO_PIN_RESET);
  g.Pin   = pines;
  g.Mode  = GPIO_MODE_OUTPUT_PP;
  g.Pull  = GPIO_NOPULL;
  g.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(M1_IN1_GPIO_Port, &g);
}

static void motor_tick(int m)               /* desde la ISR de TIM3, cada 0.5 ms */
{
  if (m_faltan[m] == 0U)
  {
    if (m_apagar[m] && ++m_ticks[m] >= per_arr) { m_bobinas(m, 0); m_apagar[m] = 0; }
    return;
  }
  if (++m_ticks[m] < m_periodo[m]) return;
  m_ticks[m] = 0;
  m_fase[m] = (uint8_t)((m_fase[m] + (m_dir[m] > 0 ? 1U : 7U)) & 7U);
  m_bobinas(m, medio_paso[m_fase[m]]);
  m_hechos[m]++;
  m_faltan[m]--;
  uint32_t borde = (m_hechos[m] < m_faltan[m]) ? m_hechos[m] : m_faltan[m];
  uint32_t baja  = borde / RAMPA_PASOS;
  m_periodo[m] = (baja + per_min >= per_arr) ? per_min : (uint16_t)(per_arr - baja);
  if (m_faltan[m] == 0U) m_apagar[m] = 1;
}

static void motor_mover(int m, int32_t medios_pasos)
{
  HAL_NVIC_DisableIRQ(TIM3_IRQn);
  m_dir[m]     = (medios_pasos >= 0) ? 1 : -1;
  m_faltan[m]  = (uint32_t)((medios_pasos >= 0) ? medios_pasos : -medios_pasos);
  m_hechos[m]  = 0;
  m_ticks[m]   = 0;
  m_periodo[m] = per_arr;
  m_apagar[m]  = 0;
  m_bobinas(m, medio_paso[m_fase[m]]);
  HAL_NVIC_EnableIRQ(TIM3_IRQn);
  m_total[m] = m_faltan[m];
  m_t0[m]    = HAL_GetTick();
  m_fc0[m]   = fc_eventos;
}

static void motor_parar(int m)
{
  HAL_NVIC_DisableIRQ(TIM3_IRQn);
  m_faltan[m] = 0;
  m_apagar[m] = 0;
  m_bobinas(m, 0);
  HAL_NVIC_EnableIRQ(TIM3_IRQn);
}

static uint8_t motor_ocupado(int m) { return (m_faltan[m] != 0U) || m_apagar[m]; }
static uint8_t algun_motor(void)    { return motor_ocupado(0) || motor_ocupado(1) || motor_ocupado(2); }

/* Cola de movimientos: solo gira un motor a la vez */
static uint8_t cola_agregar(int m, int32_t pasos)
{
  if (cola_n >= COLA_TAM) return 0;
  uint8_t i = (uint8_t)((cola_ini + cola_n) % COLA_TAM);
  cola_m[i] = (int8_t)m;
  cola_p[i] = pasos;
  cola_n++;
  return 1;
}
static void cola_vaciar(void) { cola_ini = 0; cola_n = 0; }

/* ======================= RTC (LSE, por registros) ======================= */
static uint32_t a_bcd(uint32_t v)  { return ((v / 10U) << 4) | (v % 10U); }
static uint32_t de_bcd(uint32_t b) { return ((b >> 4) & 0xFU) * 10U + (b & 0xFU); }
static void rtc_desbloquear(void)  { RTC->WPR = 0xCAU; RTC->WPR = 0x53U; }
static void rtc_bloquear(void)     { RTC->WPR = 0xFFU; }
static void rtc_esperar_rsf(void)
{
  rtc_desbloquear();
  RTC->ISR &= ~(RTC_ISR_INIT | RTC_ISR_RSF);
  rtc_bloquear();
  uint32_t t0 = HAL_GetTick();
  while (!(RTC->ISR & RTC_ISR_RSF) && (HAL_GetTick() - t0) < 100U) { }
}
/* 2 = ya corria con LSE, 1 = LSE nuevo, 0 = sin LSE (usa LSI), -1 = RTC no responde */
static int rtc_arrancar(void)
{
  __HAL_RCC_PWR_CLK_ENABLE();
  PWR->CR |= PWR_CR_DBP;
  uint32_t bdcr = RCC->BDCR;
  if ((bdcr & RCC_BDCR_RTCEN) && (bdcr & RCC_BDCR_LSERDY) &&
      (bdcr & RCC_BDCR_RTCSEL) == RCC_BDCR_RTCSEL_0 && RTC->BKP0R == RTC_MARCA)
  {
    rtc_esperar_rsf();
    return 2;
  }
  RCC->BDCR |= RCC_BDCR_BDRST;
  RCC->BDCR &= ~RCC_BDCR_BDRST;
  RCC->BDCR |= RCC_BDCR_LSEON;
  uint32_t t0 = HAL_GetTick();
  while (!(RCC->BDCR & RCC_BDCR_LSERDY) && (HAL_GetTick() - t0) < 5000U) { }
  int r;
  uint32_t prediv_s;
  if (RCC->BDCR & RCC_BDCR_LSERDY) { RCC->BDCR |= RCC_BDCR_RTCSEL_0; prediv_s = 255U; r = 1; }
  else
  {
    RCC->BDCR &= ~RCC_BDCR_LSEON;
    RCC->CSR |= RCC_CSR_LSION;
    t0 = HAL_GetTick();
    while (!(RCC->CSR & RCC_CSR_LSIRDY) && (HAL_GetTick() - t0) < 10U) { }
    RCC->BDCR |= RCC_BDCR_RTCSEL_1;
    prediv_s = 249U;
    r = 0;
  }
  RCC->BDCR |= RCC_BDCR_RTCEN;
  const char *h = __TIME__;                 /* hora de compilacion "hh:mm:ss" */
  uint32_t hh = (uint32_t)((h[0] - '0') * 10 + (h[1] - '0'));
  uint32_t mm = (uint32_t)((h[3] - '0') * 10 + (h[4] - '0'));
  uint32_t ss = (uint32_t)((h[6] - '0') * 10 + (h[7] - '0'));
  rtc_desbloquear();
  RTC->ISR = 0xFFFFFFFFU;                   /* pone INIT sin borrar banderas (como la HAL) */
  t0 = HAL_GetTick();
  while (!(RTC->ISR & RTC_ISR_INITF))
  {
    if (HAL_GetTick() - t0 > 100U) { rtc_bloquear(); return -1; }
  }
  RTC->PRER = prediv_s;
  RTC->PRER |= 127U << 16;
  RTC->TR = (a_bcd(hh) << 16) | (a_bcd(mm) << 8) | a_bcd(ss);
  RTC->DR = 0x00268101U;
  RTC->CR &= ~RTC_CR_FMT;
  RTC->ISR &= ~RTC_ISR_INIT;
  rtc_bloquear();
  RTC->BKP0R = RTC_MARCA;
  rtc_esperar_rsf();
  return r;
}
static void rtc_leer(uint8_t *h, uint8_t *m, uint8_t *s)
{
  uint32_t tr = RTC->TR;
  (void)RTC->DR;                            /* leer DR desbloquea los registros sombra */
  *h = (uint8_t)de_bcd((tr >> 16) & 0x3FU);
  *m = (uint8_t)de_bcd((tr >> 8) & 0x7FU);
  *s = (uint8_t)de_bcd(tr & 0x7FU);
}

/* ======================= watchdog ======================= */
#if USAR_IWDG
static void iwdg_iniciar(void)
{
  __HAL_DBGMCU_FREEZE_IWDG();
  IWDG->KR  = 0xCCCCU;
  IWDG->KR  = 0x5555U;
  IWDG->PR  = IWDG_PR_PR_1 | IWDG_PR_PR_0;  /* LSI / 32 -> 1 cuenta por ms */
  IWDG->RLR = 2000U;
  uint32_t t0 = HAL_GetTick();
  while (IWDG->SR != 0U && (HAL_GetTick() - t0) < 50U) { }
  IWDG->KR  = 0xAAAAU;
}
#endif

/* ======================= comandos ======================= */
static void comando(char *s)
{
  char linea[80];
  while (*s == ' ') s++;
  for (char *p = s; *p; p++) *p = (char)toupper((unsigned char)*p);
  if (*s == '\0') return;

  if (s[0] == 'M' && s[1] >= '1' && s[1] <= '3')
  {
    int m = s[1] - '1';
    char *p = s + 2;
    while (*p == ' ') p++;
    int32_t pasos = VUELTA;
    if (*p == '-' && (p[1] == '\0' || p[1] == ' ')) pasos = -VUELTA;
    else if (*p == '+' && (p[1] == '\0' || p[1] == ' ')) pasos = VUELTA;
    else if (*p) pasos = (int32_t)strtol(p, NULL, 10);
    if (pasos == 0) { bt("Cantidad invalida. Ejemplo: M2 1024\r\n"); return; }
    if (!cola_agregar(m, pasos)) { bt("Cola llena\r\n"); return; }
    snprintf(linea, sizeof linea, "M%d: %s %ld medios pasos%s\r\n", m + 1,
             pasos > 0 ? "horario" : "antihorario", (long)(pasos > 0 ? pasos : -pasos),
             (algun_motor() || cola_n > 1) ? " (en cola)" : "");
    bt(linea);
  }
  else if (s[0] == 'D')
  {
    for (int m = 0; m < 3; m++) cola_agregar(m, VUELTA);
    bt("DOSIS: M1, luego M2, luego M3\r\n");
  }
  else if (s[0] == 'A')
  {
    for (int m = 0; m < 3; m++) { cola_agregar(m, VUELTA); cola_agregar(m, -VUELTA); }
    bt("Prueba de motores uno a uno: M1, M2, M3 (ida y vuelta)\r\n");
  }
  else if (s[0] == 'S')
  {
    cola_vaciar();
    for (int m = 0; m < 3; m++) motor_parar(m);
    bt("Parado. Bobinas apagadas\r\n");
  }
  else if (s[0] == 'V' && (s[1] == '0' || s[1] == '1'))
  {
    cola_vaciar();
    for (int m = 0; m < 3; m++) motor_parar(m);
    if (s[1] == '1') { per_min = 400U; per_arr = 400U; bt("Velocidad LENTA: 200 ms por medio paso\r\n"); }
    else             { per_min = 4U;   per_arr = 12U;  bt("Velocidad NORMAL: 2 ms por medio paso\r\n"); }
  }
  else if (s[0] == 'L')
  {
    lecturas_on = !lecturas_on;
    bt(lecturas_on ? "Lecturas continuas: SI\r\n" : "Lecturas continuas: NO\r\n");
  }
  else if (s[0] == 'E')
  {
    for (int m = 0; m < 3; m++)
    {
      snprintf(linea, sizeof linea, "M%d: %s  hechos=%lu faltan=%lu fase=%u\r\n", m + 1,
               motor_ocupado(m) ? "GIRANDO" : "quieto",
               (unsigned long)m_hechos[m], (unsigned long)m_faltan[m], m_fase[m]);
      bt(linea);
    }
    snprintf(linea, sizeof linea, "LCD: %s   FC-51 eventos: %lu\r\n",
             lcd_dir ? (lcd_dir == 0x27U ? "0x27" : "0x3F") : "no responde", (unsigned long)fc_eventos);
    bt(linea);
    snprintf(linea, sizeof linea, "Dosis entregadas: M1=%lu M2=%lu M3=%lu\r\n",
             (unsigned long)dosis[0], (unsigned long)dosis[1], (unsigned long)dosis[2]);
    bt(linea);
  }
  else if (s[0] == '?') ayuda();
  else bt("Comando desconocido. Escribe ? para ver la ayuda\r\n");
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_TIM1_Init();
  MX_TIM3_Init();
  MX_TIM5_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  HAL_TIM_Base_Start(&htim1);               /* TIM1 libre a 1 MHz (us, HC-SR04, I2C) */
  m1_a_gpio();
  HAL_TIM_Base_Start_IT(&htim3);            /* tick de motores, 0.5 ms */
  rx_armar();
  bt("\r\n== SmartDose: prueba completa ==\r\n");
  if (RCC->CSR & RCC_CSR_IWDGRSTF) bt("AVISO: el reset anterior fue por WATCHDOG\r\n");
  __HAL_RCC_CLEAR_RESET_FLAGS();

  bt("RTC: arrancando el LSE (hasta 5 s)...\r\n");
  int rtc = rtc_arrancar();
  bt(rtc == 2 ? "RTC: ya corria con LSE\r\n" : rtc == 1 ? "RTC: LSE OK, hora de compilacion\r\n" :
     rtc == 0 ? "RTC: sin LSE, usando LSI (impreciso)\r\n" : "RTC: no responde\r\n");

  if (i2c_ping(0x27)) lcd_dir = 0x27; else if (i2c_ping(0x3F)) lcd_dir = 0x3F;
  if (lcd_dir) { lcd_init(); lcd_fila(0, "   SMARTDOSE"); lcd_fila(1, ""); bt("LCD: OK\r\n"); }
  else bt("LCD: no responde en 0x27 ni 0x3F\r\n");
  ayuda();
#if USAR_IWDG
  iwdg_iniciar();
#endif
#if DOSIS_AL_ARRANCAR
  for (int m = 0; m < 3; m++) cola_agregar(m, VUELTA);  /* uno tras otro */
  bt("Dosis de prueba: M1, luego M2, luego M3\r\n");
#endif
  char     linea_rx[LINEA_TAM + 1];
  uint8_t  n_rx = 0;
  uint8_t  ocupado_antes[3] = {0};
  uint8_t  hh = 0, mi = 0, ss = 0;
  uint8_t  dist_ok = 0;
  uint32_t dist_mm = 0, t_eco = HAL_GetTick(), t_info = t_eco;
  uint32_t t_pantalla0 = HAL_GetTick();     /* desde aqui cuenta el minuto de SMARTDOSE */
  uint32_t pantalla_k = 0xFFFFFFFFU;        /* ultimo mensaje DOSIS mostrado            */
  char     msg[160], f0[48], f1[48], dist[24];
  hcsr04_disparar();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
#if USAR_IWDG
    IWDG->KR = 0xAAAAU;                     /* alimentar el watchdog */
#endif
    uint32_t ahora = HAL_GetTick();

    /* 1) Comandos: se arma la linea y Enter (\r o \n) la ejecuta */
    int c;
    while ((c = rx_leer()) >= 0)
    {
      if (c == '\r' || c == '\n') { linea_rx[n_rx] = '\0'; comando(linea_rx); n_rx = 0; }
      else if (n_rx < LINEA_TAM) linea_rx[n_rx++] = (char)c;
    }

    /* 2) HC-SR04 cada 100 ms */
    if (ahora - t_eco >= PERIODO_ECO)
    {
      t_eco = ahora;
      dist_ok = (eco_listo && eco_us <= ECO_MAX_US);
      if (dist_ok) dist_mm = (uint32_t)eco_us * 10U / 58U;
      hcsr04_disparar();
    }

    /* 3) Aviso al terminar cada motor, con lo que vio el FC-51 */
    for (int m = 0; m < 3; m++)
    {
      uint8_t ocupado = motor_ocupado(m);
      if (ocupado_antes[m] && !ocupado)
      {
        /* Una vuelta completa hacia adelante = una dosis entregada */
        uint8_t es_dosis = (m_dir[m] > 0 && m_total[m] == VUELTA && m_hechos[m] == VUELTA);
        if (es_dosis) dosis[m]++;
        snprintf(msg, sizeof msg, "M%d listo: %lu/%lu medios pasos en %lu ms, FC-51 vio %lu eventos%s\r\n",
                 m + 1, (unsigned long)m_hechos[m], (unsigned long)m_total[m],
                 (unsigned long)(HAL_GetTick() - m_t0[m]), (unsigned long)(fc_eventos - m_fc0[m]),
                 es_dosis ? " -> DOSIS entregada" : "");
        bt(msg);
      }
      ocupado_antes[m] = ocupado;
    }

    /* 4) Cola de motores: cuando ninguno gira, arranca el siguiente movimiento */
    if (cola_n > 0 && !algun_motor())
    {
      int m = cola_m[cola_ini];
      int32_t pasos = cola_p[cola_ini];
      cola_ini = (uint8_t)((cola_ini + 1U) % COLA_TAM);
      cola_n--;
      motor_mover(m, pasos);
      snprintf(msg, sizeof msg, "-> M%d girando %s (%ld medios pasos), quedan %u en cola\r\n", m + 1,
               pasos > 0 ? "horario" : "antihorario", (long)(pasos > 0 ? pasos : -pasos), cola_n);
      bt(msg);
    }

    /* 5) Pantalla: SMARTDOSE el primer minuto, luego DOSIS 1, 2, 3 cada 30 s */
    uint32_t t_pant = ahora - t_pantalla0;
    int dosis_pant = 0;                     /* 0 = mostrando SMARTDOSE */
    if (t_pant >= SMARTDOSE_MS)
    {
      uint32_t k = (t_pant - SMARTDOSE_MS) / DOSIS_CADA_MS;
      dosis_pant = (int)(k % 3U) + 1;
      if (k != pantalla_k)                  /* acaba de cambiar el mensaje */
      {
        pantalla_k = k;
        snprintf(msg, sizeof msg, "Pantalla: DOSIS %d\r\n", dosis_pant);
        bt(msg);
#if PANTALLA_DISPENSA
        cola_agregar(dosis_pant - 1, VUELTA);
#endif
        t_info = ahora - PERIODO_INFO;      /* refresca la LCD en esta misma vuelta */
      }
    }

    /* 6) Cada 500 ms: linea de lecturas por el puerto serie y LCD */
    if (ahora - t_info >= PERIODO_INFO)
    {
      t_info = ahora;
      if (rtc >= 0) rtc_leer(&hh, &mi, &ss);
      uint8_t obstruido = (HAL_GPIO_ReadPin(FC51_GPIO_Port, FC51_Pin) == GPIO_PIN_RESET);
      char mot[4] = { motor_ocupado(0) ? '1' : '-', motor_ocupado(1) ? '2' : '-',
                      motor_ocupado(2) ? '3' : '-', '\0' };
      if (dist_ok) snprintf(dist, sizeof dist, "%3lu.%lu cm", (unsigned long)(dist_mm / 10U),
                            (unsigned long)(dist_mm % 10U));
      else         snprintf(dist, sizeof dist, "SIN ECO ");
      if (lecturas_on)
      {
        snprintf(msg, sizeof msg, "%02u:%02u:%02u | HC-SR04: %-9s | FC-51: %-9s ev=%lu | Motores: %s | Dosis %lu/%lu/%lu\r\n",
                 hh, mi, ss, dist, obstruido ? "OBSTRUIDO" : "LIBRE", (unsigned long)fc_eventos, mot,
                 (unsigned long)dosis[0], (unsigned long)dosis[1], (unsigned long)dosis[2]);
        bt(msg);
      }
      if (lcd_dir)
      {
        /* Fila 1: "SMARTDOSE" el primer minuto; despues "DOSIS 1/2/3" cada 30 s */
        if (dosis_pant == 0) snprintf(f0, sizeof f0, "   SMARTDOSE");
        else                 snprintf(f0, sizeof f0, "    DOSIS %d", dosis_pant);
        /* Fila 2: dosis por motor, distancia y FC-51, p. ej. "2/1/0  57cm LIB" */
        if (dist_ok) snprintf(f1, sizeof f1, "%lu/%lu/%lu %4lucm %s", (unsigned long)dosis[0],
                              (unsigned long)dosis[1], (unsigned long)dosis[2],
                              (unsigned long)(dist_mm / 10U), obstruido ? "OBS" : "LIB");
        else         snprintf(f1, sizeof f1, "%lu/%lu/%lu  ---cm %s", (unsigned long)dosis[0],
                              (unsigned long)dosis[1], (unsigned long)dosis[2], obstruido ? "OBS" : "LIB");
        lcd_fila(0, f0);
        lcd_fila(1, f1);
      }
    }
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 16;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
  RCC_OscInitStruct.PLL.PLLQ = 7;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief TIM1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM1_Init(void)
{

  /* USER CODE BEGIN TIM1_Init 0 */
  /* USER CODE END TIM1_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM1_Init 1 */
  /* USER CODE END TIM1_Init 1 */
  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 83;
  htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim1.Init.Period = 65535;
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim1, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim1, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM1_Init 2 */
  /* USER CODE END TIM1_Init 2 */

}

/**
  * @brief TIM3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM3_Init(void)
{

  /* USER CODE BEGIN TIM3_Init 0 */
  /* USER CODE END TIM3_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM3_Init 1 */
  /* USER CODE END TIM3_Init 1 */
  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 83;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = 499;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
  if (HAL_TIM_Base_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim3, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM3_Init 2 */
  /* USER CODE END TIM3_Init 2 */

}

/**
  * @brief TIM5 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM5_Init(void)
{

  /* USER CODE BEGIN TIM5_Init 0 */
  /* USER CODE END TIM5_Init 0 */

  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  /* USER CODE BEGIN TIM5_Init 1 */
  /* USER CODE END TIM5_Init 1 */
  htim5.Instance = TIM5;
  htim5.Init.Prescaler = 0;
  htim5.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim5.Init.Period = 4199;
  htim5.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim5.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
  if (HAL_TIM_PWM_Init(&htim5) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim5, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim5, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_ConfigChannel(&htim5, &sConfigOC, TIM_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_ConfigChannel(&htim5, &sConfigOC, TIM_CHANNEL_3) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_ConfigChannel(&htim5, &sConfigOC, TIM_CHANNEL_4) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM5_Init 2 */
  /* USER CODE END TIM5_Init 2 */
  HAL_TIM_MspPostInit(&htim5);

}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */
  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */
  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 9600;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */
  /* USER CODE END USART1_Init 2 */

}

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA2_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA2_Stream2_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA2_Stream2_IRQn, 4, 0);
  HAL_NVIC_EnableIRQ(DMA2_Stream2_IRQn);

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */
  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, M2_IN1_Pin|M2_IN2_Pin|M2_IN3_Pin|M2_IN4_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, M3_IN4_Pin|M3_IN3_Pin|M3_IN2_Pin|M3_IN1_Pin
                          |TRIG_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, I2C_SCL_Pin|I2C_SDA_Pin, GPIO_PIN_SET);

  /*Configure GPIO pins : M2_IN1_Pin M2_IN2_Pin M2_IN3_Pin M2_IN4_Pin */
  GPIO_InitStruct.Pin = M2_IN1_Pin|M2_IN2_Pin|M2_IN3_Pin|M2_IN4_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : M3_IN4_Pin M3_IN3_Pin M3_IN2_Pin M3_IN1_Pin
                           TRIG_Pin */
  GPIO_InitStruct.Pin = M3_IN4_Pin|M3_IN3_Pin|M3_IN2_Pin|M3_IN1_Pin
                          |TRIG_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pins : I2C_SCL_Pin I2C_SDA_Pin */
  GPIO_InitStruct.Pin = I2C_SCL_Pin|I2C_SDA_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : FC51_Pin */
  GPIO_InitStruct.Pin = FC51_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(FC51_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : ECHO_Pin */
  GPIO_InitStruct.Pin = ECHO_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING_FALLING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(ECHO_GPIO_Port, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI4_IRQn, 1, 0);
  HAL_NVIC_EnableIRQ(EXTI4_IRQn);

  HAL_NVIC_SetPriority(EXTI15_10_IRQn, 2, 0);
  HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);

  /* USER CODE BEGIN MX_GPIO_Init_2 */
  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if (GPIO_Pin == ECHO_Pin)
  {
    uint16_t t = (uint16_t)TIM1->CNT;
    if (HAL_GPIO_ReadPin(ECHO_GPIO_Port, ECHO_Pin) == GPIO_PIN_SET) eco_t0 = t;
    else { eco_us = (uint16_t)(t - eco_t0); eco_listo = 1; }
  }
  else if (GPIO_Pin == FC51_Pin)
  {
    uint32_t t = HAL_GetTick();
    if (t - fc_ultimo_ms >= 20U) fc_eventos++;   /* antirrebote: 20 ms sin flancos */
    fc_ultimo_ms = t;
  }
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM3)
  {
    motor_tick(0);
    motor_tick(1);
    motor_tick(2);
  }
}

/* Trama recibida (IDLE o buffer lleno): se copia al anillo y se vuelve a armar */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
  if (huart->Instance != USART1) return;
  for (uint16_t i = 0; i < Size; i++)
  {
    uint8_t sig = (uint8_t)((ani_in + 1U) % sizeof anillo);
    if (sig == ani_out) break;
    anillo[ani_in] = rx_dma[i];
    ani_in = sig;
  }
  rx_armar();
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1) rx_armar();
}

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
