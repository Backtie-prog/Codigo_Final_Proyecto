/* .------------------------------------------------------------------------.
 * | @file   bluetooth.c                                          ((( o ))) |
 * |                                                                        |
 * | @brief  Transmision al HC-06 por USART1 con cola circular e            |
 * |         interrupcion.                                                  |
 * |                                                                        |
 * | HAL_UART_Transmit_IT envia el tramo contiguo de la cola y el callback  |
 * | de fin de transmision encadena el siguiente; el lazo principal nunca   |
 * | espera los ~1 ms por byte que tarda la UART a 9600 bps.                |
 * '------------------------------------------------------------------------' */
#include "bluetooth.h"

#define TX_MASCARA  (BT_TX_TAM - 1U)

static UART_HandleTypeDef *bt_uart;
static uint8_t tx_buf[BT_TX_TAM];
static volatile uint16_t tx_cabeza = 0;     /* donde escribe el lazo */
static volatile uint16_t tx_cola = 0;       /* donde lee la ISR */
static volatile uint16_t tx_en_curso = 0;   /* bytes entregados a la HAL */

/* ~~ Internas ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */
/* Debe llamarse con interrupciones deshabilitadas o desde la ISR de TX. */
static void tx_arrancar(void)
{
  if (tx_en_curso != 0U || tx_cabeza == tx_cola) return;

  uint16_t n = (tx_cabeza > tx_cola) ? (uint16_t)(tx_cabeza - tx_cola)
                                     : (uint16_t)(BT_TX_TAM - tx_cola);
  tx_en_curso = n;
  if (HAL_UART_Transmit_IT(bt_uart, &tx_buf[tx_cola], n) != HAL_OK)
  {
    tx_en_curso = 0;
  }
}

static void tx_disparar(void)
{
  uint32_t primask = __get_PRIMASK();
  __disable_irq();
  tx_arrancar();
  __set_PRIMASK(primask);
}

/* ~~ API publica ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */
void bt_init(UART_HandleTypeDef *huart)
{
  bt_uart = huart;
}

void bt_enviar(const char *texto)
{
  while (*texto != '\0')
  {
    uint16_t siguiente = (uint16_t)((tx_cabeza + 1U) & TX_MASCARA);
    while (siguiente == tx_cola)
    {
      tx_disparar();                  /* cola llena: vaciar antes de seguir */
    }
    tx_buf[tx_cabeza] = (uint8_t)*texto++;
    tx_cabeza = siguiente;
  }
  tx_disparar();
}

void bt_printf(const char *fmt, ...)
{
  char linea[BT_LINEA_MAX];
  va_list ap;
  va_start(ap, fmt);
  txt_vformato(linea, sizeof(linea), fmt, ap);
  va_end(ap);
  bt_enviar(linea);
}

/* ~~ Interrupcion (fin de transmision) ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */
void bt_tx_isr(void)
{
  tx_cola = (uint16_t)((tx_cola + tx_en_curso) & TX_MASCARA);
  tx_en_curso = 0;
  tx_arrancar();
}
