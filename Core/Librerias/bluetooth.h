/* .------------------------------------------------------------------------.
 * | @file   bluetooth.h                                          ((( o ))) |
 * |                                                                        |
 * | @brief  Transmision al HC-06 por USART1 con cola circular e            |
 * |         interrupcion. La recepcion la hace la libreria UARTRX (DMA +   |
 * |         deteccion IDLE).                                               |
 * '------------------------------------------------------------------------' */
#ifndef BLUETOOTH_H
#define BLUETOOTH_H

#include "main.h"
#include "texto.h"

/* La respuesta completa de ESTADO ocupa ~320 B: con 512 B cabe entera y
 * bt_enviar nunca deja esperando al lazo (a 9600 baudios serian ~45 ms). */
#define BT_TX_TAM     512U    /* potencia de 2 */
#define BT_LINEA_MAX  96U     /* maximo por llamada a bt_printf */

_Static_assert((BT_TX_TAM & (BT_TX_TAM - 1U)) == 0U, "BT_TX_TAM debe ser potencia de 2");

void bt_init(UART_HandleTypeDef *huart);

/* Encola texto y lo envia por interrupcion. Si la cola esta llena espera a
 * que la ISR libere espacio, asi nunca se pierden mensajes. No llamar desde
 * una interrupcion. */
void bt_enviar(const char *texto);

/* Como printf, pero solo %s %c %u %02u (ver texto.h) y sin la libreria C. */
void bt_printf(const char *fmt, ...);

/* Llamar desde HAL_UART_TxCpltCallback (USART1). */
void bt_tx_isr(void);

#endif /* BLUETOOTH_H */
