# SmartDose · Parte B: pruebas por componente (STM32F401CC, 84 MHz)

## Cómo usar estas pruebas

- Todas suponen que el `.ioc` está configurado como en la **Parte A** y que el código ya
  se generó, así que existen `htim1`, `htim3`, `htim5`, `huart1`, `MX_*_Init()` y las
  etiquetas `ECHO_Pin`, `FC51_Pin`, `TRIG_Pin`, etc.
- Cada prueba indica en qué bloque `/* USER CODE BEGIN x */` va cada trozo. El bloque
  **3** está **dentro** del `while (1)`, justo después de `USER CODE END WHILE`.
- **Una prueba a la vez.** Antes de pegar la siguiente, vacía los bloques de la anterior.
  Varias definen la misma función (`HAL_GPIO_EXTI_Callback`, `bt()`…) y chocarían.
- Solo usan HAL y registros. No dependen de `Core/Librerias`. Las librerías de
  SmartDose están copiadas en `Prueba_componentes/Core/Librerias` y se compilan, pero
  las pruebas no las llaman. En esa copia, `HAL_TIM_PeriodElapsedCallback` de
  `timer.c` es `__weak`, para que las pruebas 6, 7, 8 y 10 puedan definir el suyo.
- **Verificado:** las 10 pruebas (y las variantes de los motores) compilan sin avisos
  con `arm-none-eabi-gcc -Wall -Wextra` contra la HAL F4 V1.28.3 y tu `main.c` F401
  generado. Ocupan de 10 a 18 KB de Flash y unos 2 KB de RAM. Compilar no es probar en
  la placa: el comportamiento lo confirmas tú con cada prueba.
- Los textos por Bluetooth se ven en el celular con una app tipo *Serial Bluetooth
  Terminal* (HC-06: PIN 1234). En Proteus se ven con el **Virtual Terminal**.

### Propiedades de Proteus que aplican a TODAS las pruebas

| Componente | Propiedad | Valor |
|---|---|---|
| STM32F401CC | **Program File** | `build/Debug/<proyecto>.elf` (el `.elf` permite depurar con el código fuente; el `.hex` también sirve) |
| STM32F401CC | Crystal Frequency (OSC) | Da igual: el firmware usa el **HSI**, no el HSE |
| Barra inferior de Proteus | *CPU load* / tiempo de simulación | Si la carga llega al 100 %, la simulación va **más lenta que el tiempo real**. El LED, los motores y el reloj se ven lentos aunque el firmware esté bien |
| Virtual Terminal | Baud Rate / Data Bits / Parity / Stop Bits | 9600 / 8 / NONE / 1. **RXD** del terminal a **PA9** y **TXD** del terminal a **PA10** |
| COMPIM (si usas el celular o el PC real) | Physical Baud / Virtual Baud | 9600 / 9600. Mismo cruce que el Virtual Terminal |

### Datos que supuse (corrígeme si no es así)

1. Las pull-up de SCL/SDA (4,7k y 5,1k) van a **5 V**, igual que el PCF8574. Si van a
   3,3 V, puede fallar: el PCF8574 alimentado a 5 V necesita VIH ≥ 0,7·5 = 3,5 V.
2. La Black Pill es de WeAct: **LED en PC13 activo en bajo** y **botón KEY en PA0**
   (PA0 es M1_IN4). No pulses KEY con el motor 1 encendido: pondrías a GND una salida
   que está en alto.
3. Para el 28BYJ-48 uso 4096 medios pasos por vuelta, como pediste. La relación real
   es 63,68:1, así que una vuelta exacta son unos 4076 medios pasos y con 4096 se pasa
   ~1,7°.
4. En la placa real, PA8 está libre. La prueba 1 lo usa como salida de reloj opcional,
   y eso no cambia el esquemático.

---

## Prueba 1 · Reloj y "hola mundo" (LED PC13 a 1 Hz)

PC13 no está en el `.ioc`. La prueba lo configura en código para no tocar la
configuración. Además saca SYSCLK/5 = **16,8 MHz por PA8** (MCO1) para medir el reloj
real con osciloscopio. Si `HAL_RCC_GetSysClockFreq()` no da 84 MHz, el LED parpadea
**rápido (5 Hz)** como aviso.

**`/* USER CODE BEGIN 0 */`**

```c
/* PRUEBA 1: LED PC13 a 1 Hz y comprobacion del reloj (84 MHz).
 * PC13 no esta en el .ioc: se configura aqui para no tocar la configuracion. */
static void led_init(void)
{
  GPIO_InitTypeDef g = {0};
  __HAL_RCC_GPIOC_CLK_ENABLE();
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);   /* LED de la Black Pill: activo en bajo */
  g.Pin   = GPIO_PIN_13;
  g.Mode  = GPIO_MODE_OUTPUT_PP;
  g.Pull  = GPIO_NOPULL;
  g.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &g);
}
```

**`/* USER CODE BEGIN 2 */`**

```c
  led_init();
  /* Opcional: PA8 (MCO1) saca SYSCLK/5 = 16.8 MHz para medirlo con osciloscopio.
   * PA8 no esta conectado a nada en el esquematico. */
  HAL_RCC_MCOConfig(RCC_MCO1, RCC_MCO1SOURCE_PLLCLK, RCC_MCODIV_5);
  /* Si el reloj NO quedo en 84 MHz, el LED parpadea rapido (5 Hz) como aviso */
  uint32_t semiperiodo_ms = (HAL_RCC_GetSysClockFreq() == 84000000U) ? 500U : 100U;
```

**`/* USER CODE BEGIN 3 (dentro del while (1)) */`**

```c
    HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
    HAL_Delay(semiperiodo_ms);
```

**Qué debes ver**
- **Placa real:** el LED azul se enciende 0,5 s y se apaga 0,5 s. Cuenta 10 parpadeos
  con un cronómetro: deben ser 10 s ±0,1 s. En PA8, el osciloscopio debe marcar 16,8 MHz.
- **Proteus:** el cuadrito de estado lógico de PC13 alterna rojo/azul cada 0,5 s de
  *tiempo de simulación*. La Black Pill tiene el LED en la placa, pero en tu esquemático
  no hay LED. Para verlo puedes poner un **LOGICPROBE** temporal en PC13 y borrarlo
  después; eso no cambia el circuito.

| Falla | Causa probable | Cómo medirla |
|---|---|---|
| Nada parpadea y el ST-Link no conecta | Sin 3,3 V, BOOT0 en 1, SWD mal cableado | Multímetro: 3,3 V en el pin 3V3. BOOT0 a GND. SWDIO→PA13, SWCLK→PA14, GND común |
| Parpadeo rápido (5 Hz) | El reloj no quedó en 84 MHz (mal el PLL en CubeMX) | Revisa `SystemClock_Config`: PLLN=336, P=/4. Osciloscopio en PA8 ≠ 16,8 MHz |
| El LED no hace nada y el depurador se detiene en `Error_Handler()` | `SystemClock_Config` falló | Pon un breakpoint en `Error_Handler` y mira la pila de llamadas. Suele ser un valor de PLL fuera de rango |
| 10 parpadeos tardan mucho más de 10 s **solo en Proteus** | La simulación va más lenta que el tiempo real | Mira la carga de CPU de Proteus. No es un error del firmware |
| Se queda colgado en `HAL_Delay` | SysTick con prioridad 15 o deshabilitado | NVIC en CubeMX: SysTick = 0 |

---

## Prueba 2 · Bluetooth HC-06 (USART1, 9600 8N1)

### 2A. Modo bloqueante

**`/* USER CODE BEGIN Includes */`**

```c
#include <stdio.h>
#include <string.h>
```

**`/* USER CODE BEGIN 0 */`**

```c
/* PRUEBA 2A: HC-06 por USART1 en modo bloqueante (sin DMA ni interrupciones) */
static void bt(const char *s)
{
  HAL_UART_Transmit(&huart1, (uint8_t *)s, (uint16_t)strlen(s), 200);
}
```

**`/* USER CODE BEGIN 2 */`**

```c
  bt("\r\nSmartDose - prueba 2A: UART bloqueante 9600 8N1\r\n");
  uint32_t t_envio = HAL_GetTick();
  uint32_t n = 0;
  char linea[40];
  uint8_t c;
```

**`/* USER CODE BEGIN 3 (dentro del while (1)) */`**

```c
    /* Eco byte a byte: espera como maximo 10 ms por cada byte */
    if (HAL_UART_Receive(&huart1, &c, 1, 10) == HAL_OK)
    {
      HAL_UART_Transmit(&huart1, &c, 1, 10);
    }
    /* Un mensaje por segundo */
    if (HAL_GetTick() - t_envio >= 1000U)
    {
      t_envio += 1000U;
      snprintf(linea, sizeof linea, "Hola #%lu\r\n", (unsigned long)n++);
      bt(linea);
    }
```

### 2B. Con `HAL_UARTEx_ReceiveToIdle_DMA`

El DMA llena `rx_dma`. Cuando la línea queda en silencio un carácter (IDLE), la HAL
llama a `HAL_UARTEx_RxEventCallback` con el número de bytes. En modo **Normal** hay que
volver a armar la recepción en cada callback. Se desactiva la interrupción de mitad de
buffer (HT) para que el callback no llegue partido.

**`/* USER CODE BEGIN Includes */`**

```c
#include <stdio.h>
#include <string.h>
```

**`/* USER CODE BEGIN PV */`**

```c
#define RX_TAM 64
static uint8_t rx_dma[RX_TAM];            /* aqui escribe el DMA                  */
static uint8_t rx_copia[RX_TAM];          /* copia de la ultima trama completa    */
static volatile uint16_t rx_len = 0;      /* bytes en rx_copia (0 = no hay nada)  */
static volatile uint32_t rx_errores = 0;
```

**`/* USER CODE BEGIN 0 */`**

```c
/* PRUEBA 2B: eco con HAL_UARTEx_ReceiveToIdle_DMA (DMA2 Stream2 + IDLE) */
static void bt(const char *s)
{
  HAL_UART_Transmit(&huart1, (uint8_t *)s, (uint16_t)strlen(s), 200);
}

static void rx_armar(void)
{
  HAL_UARTEx_ReceiveToIdle_DMA(&huart1, rx_dma, RX_TAM);
  __HAL_DMA_DISABLE_IT(huart1.hdmarx, DMA_IT_HT);   /* sin aviso a mitad de buffer */
}
```

**`/* USER CODE BEGIN 2 */`**

```c
  bt("\r\nSmartDose - prueba 2B: eco con ReceiveToIdle_DMA\r\n");
  rx_armar();
  uint32_t t_envio = HAL_GetTick();
  uint32_t n = 0;
  char linea[48];
```

**`/* USER CODE BEGIN 3 (dentro del while (1)) */`**

```c
    if (rx_len != 0U)
    {
      bt("Eco: ");
      HAL_UART_Transmit(&huart1, rx_copia, rx_len, 200);
      bt("\r\n");
      rx_len = 0;                          /* libera rx_copia para la siguiente trama */
    }
    if (HAL_GetTick() - t_envio >= 1000U)
    {
      t_envio += 1000U;
      snprintf(linea, sizeof linea, "Vivo #%lu (errores UART: %lu)\r\n",
               (unsigned long)n++, (unsigned long)rx_errores);
      bt(linea);
    }
```

**`/* USER CODE BEGIN 4 */`**

```c
/* Llega al detectar IDLE (fin de trama) o con el buffer lleno */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
  if (huart->Instance != USART1) return;
  if (rx_len == 0U && Size > 0U)           /* si el lazo aun no envio la anterior, se descarta */
  {
    memcpy(rx_copia, rx_dma, Size);
    rx_len = Size;
  }
  rx_armar();                              /* en modo Normal hay que volver a armar */
}

/* Ruido, overrun, error de trama: se cuenta y se vuelve a armar */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance != USART1) return;
  rx_errores++;
  rx_armar();
}
```

**Qué debes ver**
- **Placa real:** empareja el HC-06 desde el celular (PIN 1234). Su LED pasa de
  parpadeo rápido a **fijo** cuando la app se conecta. Llega `Hola #0`, `Hola #1`… y lo
  que escribes vuelve como eco. En 2B, cada mensaje vuelve entero en una línea:
  `Eco: hola mundo`.
- **Proteus:** en el Virtual Terminal aparece el texto. Para escribir, haz clic dentro
  del terminal y teclea. En 2A el eco sale letra por letra; en 2B sale la palabra
  completa cuando dejas de teclear.

| Falla | Causa probable | Cómo medirla |
|---|---|---|
| El HC-06 no aparece o no se empareja | Sin 5 V, o GND no común | Multímetro: 5 V entre VCC y GND **en el módulo** |
| Empareja, pero no llega nada | TX/RX sin cruzar (PA9 debe ir a **RXD** del HC-06) | Analizador lógico u osciloscopio en PA9: ráfagas cada 1 s. Si las hay en PA9 pero no llegan, el cable va al pin equivocado |
| Llegan caracteres basura | Baudios distintos (HC-06 reconfigurado a otra velocidad) o reloj mal | Analizador en PA9: un bit debe durar **104 µs**. Si dura eso, el problema es el HC-06. Prueba enviando `AT` (sin \r\n) con la app **desconectada**: debe responder `OK` |
| El texto sale pero el eco no | Falta el cable HC-06 TXD → PA10 | Osciloscopio en PA10 mientras escribes en el celular |
| 2A pierde letras al escribir rápido | Normal: mientras transmite no puede recibir | Por eso existe 2B |
| 2B no hace eco nunca | `MX_DMA_Init` después de `MX_USART1_UART_Init`, o no está marcada "USART1 global interrupt" | Revisa el orden en `main()` y el NVIC. El contador `errores UART` sube si hay overrun o ruido |
| Proteus: no sale nada en el terminal | RXD/TXD del Virtual Terminal invertidos, o baudios ≠ 9600 | Propiedades del Virtual Terminal |

---

## Prueba 3 · LCD 16x2 + PCF8574 por I2C de software (PB12/PB13)

Primero comprueba que el bus esté libre: las dos líneas deben leerse en 1 con las
pull-up. Después recorre las direcciones 0x08 a 0x77 e informa por Bluetooth cuáles
responden. Si encuentra un PCF8574 (0x20 a 0x27) o un PCF8574A (0x38 a 0x3F), lo
inicializa y escribe "Hola" en la fila 1 y un contador en la fila 2.
El I2C va a unos 100 kHz y las esperas usan `TIM1->CNT` (1 µs por cuenta).

**`/* USER CODE BEGIN Includes */`**

```c
#include <stdio.h>
#include <string.h>
```

**`/* USER CODE BEGIN PV */`**

```c
static uint8_t lcd_dir = 0;               /* direccion de 7 bits hallada (0x27 o 0x3F) */
```

**`/* USER CODE BEGIN 0 */`**

```c
/* PRUEBA 3: escaner I2C + LCD 16x2 con PCF8574 por I2C de software.
 * SCL = PB12, SDA = PB13, ambos open-drain con pull-up externa.
 * Escribir 1 = soltar la linea (la sube la resistencia); 0 = bajarla. */
static void bt(const char *s)
{
  HAL_UART_Transmit(&huart1, (uint8_t *)s, (uint16_t)strlen(s), 200);
}

/* Espera en microsegundos con el contador libre de TIM1 (1 MHz) */
static void us(uint16_t t)
{
  uint16_t t0 = (uint16_t)TIM1->CNT;
  while ((uint16_t)(TIM1->CNT - t0) < t) { }
}

#define SCL_H()   (GPIOB->BSRR = GPIO_PIN_12)
#define SCL_L()   (GPIOB->BSRR = (uint32_t)GPIO_PIN_12 << 16)
#define SDA_H()   (GPIOB->BSRR = GPIO_PIN_13)
#define SDA_L()   (GPIOB->BSRR = (uint32_t)GPIO_PIN_13 << 16)
#define SCL_LEE() ((GPIOB->IDR & GPIO_PIN_12) != 0U)
#define SDA_LEE() ((GPIOB->IDR & GPIO_PIN_13) != 0U)

/* Suelta el bus y comprueba que las dos lineas suben. Si un esclavo quedo
 * reteniendo SDA, le da 9 pulsos de reloj para que la libere. */
static uint8_t i2c_bus_libre(void)
{
  SDA_H(); SCL_H(); us(10);
  for (int i = 0; i < 9 && SCL_LEE() && !SDA_LEE(); i++)
  {
    SCL_L(); us(5); SCL_H(); us(5);
  }
  return SCL_LEE() && SDA_LEE();
}

static void i2c_inicio(void) { SDA_H(); SCL_H(); us(5); SDA_L(); us(5); SCL_L(); us(5); }
static void i2c_fin(void)    { SDA_L(); us(5); SCL_H(); us(5); SDA_H(); us(5); }

/* Envia un byte; devuelve 1 si el esclavo respondio ACK */
static uint8_t i2c_byte(uint8_t b)
{
  for (int i = 0; i < 8; i++)
  {
    if (b & 0x80U) SDA_H(); else SDA_L();
    b <<= 1;
    us(5); SCL_H(); us(5); SCL_L();
  }
  SDA_H(); us(5); SCL_H(); us(3);          /* noveno pulso: el esclavo baja SDA = ACK */
  uint8_t ack = !SDA_LEE();
  us(2); SCL_L(); us(5);
  return ack;
}

static uint8_t i2c_ping(uint8_t dir7)
{
  i2c_inicio();
  uint8_t ack = i2c_byte((uint8_t)(dir7 << 1));
  i2c_fin();
  return ack;
}

static uint8_t pcf_escribir(uint8_t v)
{
  i2c_inicio();
  uint8_t ok = i2c_byte((uint8_t)(lcd_dir << 1)) && i2c_byte(v);
  i2c_fin();
  return ok;
}

/* PCF8574 -> LCD: P7..P4 = D7..D4, P3 = luz, P2 = E, P1 = RW, P0 = RS */
#define LCD_RS 0x01U
#define LCD_E  0x04U
#define LCD_BL 0x08U

static void lcd_nibble(uint8_t nib, uint8_t rs)
{
  uint8_t v = (uint8_t)((nib << 4) | LCD_BL | rs);   /* RW = 0 siempre (solo escritura) */
  pcf_escribir(v | LCD_E);
  us(1);
  pcf_escribir(v);                                   /* flanco de bajada de E: la LCD lee */
  us(50);
}

static void lcd_byte(uint8_t b, uint8_t rs) { lcd_nibble(b >> 4, rs); lcd_nibble(b & 0x0FU, rs); }

static void lcd_cmd(uint8_t c)
{
  lcd_byte(c, 0);
  if (c <= 0x03U) HAL_Delay(2);             /* borrar e ir a inicio tardan ~1.6 ms */
}

static void lcd_init(void)
{
  HAL_Delay(50);                            /* la LCD necesita >40 ms tras encender */
  lcd_nibble(0x03, 0); HAL_Delay(5);        /* secuencia de reinicio del HD44780  */
  lcd_nibble(0x03, 0); us(150);
  lcd_nibble(0x03, 0); us(150);
  lcd_nibble(0x02, 0); us(150);             /* desde aqui, modo 4 bits */
  lcd_cmd(0x28);                            /* 4 bits, 2 filas, 5x8   */
  lcd_cmd(0x08);                            /* pantalla apagada       */
  lcd_cmd(0x01);                            /* borrar                 */
  lcd_cmd(0x06);                            /* cursor avanza          */
  lcd_cmd(0x0C);                            /* pantalla encendida, sin cursor */
}

static void lcd_pos(uint8_t fila, uint8_t col) { lcd_cmd((uint8_t)((fila ? 0xC0U : 0x80U) + col)); }
static void lcd_texto(const char *s)           { while (*s) lcd_byte((uint8_t)*s++, LCD_RS); }
```

**`/* USER CODE BEGIN 2 */`**

```c
  HAL_TIM_Base_Start(&htim1);               /* TIM1 libre a 1 MHz para us() */
  char linea[64];
  bt("\r\nSmartDose - prueba 3: escaner I2C (SCL=PB12, SDA=PB13)\r\n");
  if (!i2c_bus_libre())
  {
    snprintf(linea, sizeof linea, "ERROR bus: SCL=%d SDA=%d (deben ser 1). Pull-up o corto\r\n",
             SCL_LEE(), SDA_LEE());
    bt(linea);
  }
  for (uint8_t d = 0x08; d <= 0x77; d++)
  {
    if (i2c_ping(d))
    {
      snprintf(linea, sizeof linea, "  responde 0x%02X (en 8 bits: 0x%02X)\r\n", d, (unsigned)(d << 1));
      bt(linea);
      if ((d >= 0x20U && d <= 0x27U) || (d >= 0x38U && d <= 0x3FU)) lcd_dir = d;  /* PCF8574 / 8574A */
    }
  }
  if (lcd_dir == 0U)
  {
    bt("  No hay PCF8574. Revisa 5V, GND, pull-ups y que SDA/SCL no esten cruzados\r\n");
  }
  else
  {
    snprintf(linea, sizeof linea, "LCD en 0x%02X: escribiendo...\r\n", lcd_dir);
    bt(linea);
    lcd_init();
    lcd_pos(0, 0);
    lcd_texto("Hola");
  }
  uint32_t cuenta = 0, t_lcd = HAL_GetTick();
```

**`/* USER CODE BEGIN 3 (dentro del while (1)) */`**

```c
    if (lcd_dir != 0U && HAL_GetTick() - t_lcd >= 500U)
    {
      t_lcd += 500U;
      snprintf(linea, sizeof linea, "Cuenta: %-8lu", (unsigned long)cuenta++);
      lcd_pos(1, 0);
      lcd_texto(linea);
    }
```

**Qué debes ver**
- **Por Bluetooth:** `responde 0x27 (en 8 bits: 0x4E)`, o `0x3F` si es un PCF8574A.
- **En la LCD:** `Hola` en la fila 1 y `Cuenta: 0, 1, 2…` en la fila 2, que sube cada 0,5 s.
- **Proteus:** igual. Pon el instrumento **I2C DEBUGGER** en SDA/SCL: debe mostrar
  `S 4E A xx A P`. Una **N** después de `4E` significa que nadie respondió en esa
  dirección.

| Falla | Causa probable | Cómo medirla |
|---|---|---|
| `ERROR bus: SCL=0 …` o `SDA=0` | Falta la pull-up, hay un corto a GND o el pin está mal configurado (no open-drain) | Multímetro con todo en reposo: SCL y SDA deben estar en ~5 V (o ~3,3 V si las pull-up van a 3,3 V) |
| Ninguna dirección responde | PCF8574 sin 5 V, SDA y SCL cruzados, o pull-up a 3,3 V con el PCF a 5 V | Osciloscopio en SCL: deben verse ráfagas de 9 pulsos. Con el analizador lógico (decodificador I2C), todas las direcciones dan NAK |
| **Luz de fondo encendida pero sin letras** | **Contraste**: el potenciómetro azul del módulo | Gíralo despacio con el programa corriendo hasta que aparezcan las letras |
| Fila 1 con 16 cuadros negros y fila 2 vacía | La LCD tiene tensión pero no se inicializó (dirección o secuencia de 4 bits) | Revisa que el escáner encuentre la dirección. El analizador debe mostrar los bytes del nibble 0x3 con E=1 y luego E=0 |
| Caracteres raros o desordenados | El mapeo del PCF no es P7-P4 = D7-D4, P2 = E, P0 = RS (hay módulos distintos) | Decodifica con el analizador: el byte enviado debe tener el nibble de datos en los bits altos |
| Sin luz de fondo | Bit P3 (0x08) en 0, o falta el jumper "LED" del módulo | Mide la tensión del jumper LED del módulo |
| Proteus: no responde | Pines A0-A2 del PCF8574 no puestos a 1 (0x27 = A2 A1 A0 = 111), o usaste el modelo PCF8574**A** | Revisa A0-A2 y el nombre del modelo. El LM016L de Proteus no simula luz de fondo ni contraste |

---

## Prueba 4 · Sensor IR FC-51 (PB14, activo en bajo)

Cuenta los flancos de bajada por EXTI14, crudos y con un antirrebote de 20 ms. El lazo
lee el nivel e informa en cada cambio y una vez por segundo. Durante esta prueba se
desactiva EXTI4: si el HC-SR04 no está conectado, ECHO (PB4, sin pull) queda flotando
y podría generar interrupciones en ráfagas.

**`/* USER CODE BEGIN Includes */`**

```c
#include <stdio.h>
#include <string.h>
```

**`/* USER CODE BEGIN PV */`**

```c
static volatile uint32_t fc_flancos = 0;  /* flancos de bajada crudos (con rebotes) */
static volatile uint32_t fc_eventos = 0;  /* obstrucciones separadas por >= 20 ms   */
static volatile uint32_t fc_ultimo_ms = 0;
```

**`/* USER CODE BEGIN 0 */`**

```c
/* PRUEBA 4: sensor IR FC-51 en PB14 (activo en bajo, EXTI14 flanco de bajada) */
static void bt(const char *s)
{
  HAL_UART_Transmit(&huart1, (uint8_t *)s, (uint16_t)strlen(s), 200);
}
```

**`/* USER CODE BEGIN 2 */`**

```c
  /* Aisla la prueba: si el HC-SR04 no esta conectado, ECHO (PB4, sin pull)
   * queda flotando y podria disparar EXTI4 en rafagas. */
  HAL_NVIC_DisableIRQ(EXTI4_IRQn);
  bt("\r\nSmartDose - prueba 4: FC-51 en PB14\r\n");
  char linea[64];
  uint32_t t_info = HAL_GetTick();
  GPIO_PinState antes = HAL_GPIO_ReadPin(FC51_GPIO_Port, FC51_Pin);
```

**`/* USER CODE BEGIN 3 (dentro del while (1)) */`**

```c
    GPIO_PinState ahora = HAL_GPIO_ReadPin(FC51_GPIO_Port, FC51_Pin);
    /* Informa en cada cambio de nivel y, si no hay cambios, cada segundo */
    if (ahora != antes || HAL_GetTick() - t_info >= 1000U)
    {
      t_info = HAL_GetTick();
      antes = ahora;
      snprintf(linea, sizeof linea, "FC-51: %-9s nivel=%d flancos=%lu eventos=%lu\r\n",
               (ahora == GPIO_PIN_RESET) ? "OBSTRUIDO" : "LIBRE", (int)ahora,
               (unsigned long)fc_flancos, (unsigned long)fc_eventos);
      bt(linea);
    }
    HAL_Delay(20);
```

**`/* USER CODE BEGIN 4 */`**

```c
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if (GPIO_Pin == FC51_Pin)
  {
    uint32_t t = HAL_GetTick();
    fc_flancos++;
    if (t - fc_ultimo_ms >= 20U) fc_eventos++;   /* antirrebote: 20 ms sin flancos */
    fc_ultimo_ms = t;
  }
}
```

**Qué debes ver**
- **Placa real:** sin obstáculo, `LIBRE nivel=1`. Pasa la mano a unos 5 cm:
  `OBSTRUIDO nivel=0` y el LED verde del módulo se enciende. `eventos` sube **1 por
  pasada**. `flancos` puede subir algo más por rebotes; eso es normal.
- **Proteus:** si no tienes un modelo de FC-51, simula su salida con un **LOGICSTATE** o
  un pulsador a GND en PB14. Si tu modelo de librería tiene un pin *TestPin*, ponle un
  LOGICSTATE.

| Falla | Causa probable | Cómo medirla |
|---|---|---|
| Siempre OBSTRUIDO | Potenciómetro demasiado sensible, superficie cercana que refleja, o luz solar | Multímetro en OUT: ~0 V sin obstáculo. Gira el potenciómetro hasta que se apague el LED |
| Siempre LIBRE | Sin 5 V en el módulo, o el potenciómetro al mínimo | 5 V entre VCC y GND del módulo. OUT debe bajar a ~0 V al tapar el sensor |
| `nivel` cambia pero `flancos` no sube | No está habilitada la "EXTI line[15:10]" en el NVIC | Revisa el NVIC. Pon un breakpoint en `HAL_GPIO_EXTI_Callback` |
| `flancos` sube cientos por pasada | Señal lenta o con ruido cerca del umbral del comparador | Osciloscopio en OUT: flanco con oscilaciones. El antirrebote (`eventos`) lo compensa |

---

## Prueba 5 · HC-SR04 (TRIG = PB3, ECHO = PB4 + TIM1)

Cada 100 ms lee el eco anterior y lanza un pulso TRIG de 10 µs. La interrupción de ECHO
guarda `TIM1->CNT` en la subida y en la bajada. La resta en 16 bits funciona aunque el
contador se desborde. Distancia: `cm = µs / 58`.

**`/* USER CODE BEGIN Includes */`**

```c
#include <stdio.h>
#include <string.h>
```

**`/* USER CODE BEGIN PV */`**

```c
static volatile uint16_t eco_t0 = 0;      /* TIM1->CNT en el flanco de subida de ECHO */
static volatile uint16_t eco_us = 0;      /* ancho del pulso ECHO en microsegundos   */
static volatile uint8_t  eco_listo = 0;
```

**`/* USER CODE BEGIN 0 */`**

```c
/* PRUEBA 5: HC-SR04. TRIG = PB3 (salida), ECHO = PB4 (EXTI4, ambos flancos).
 * TIM1 corre libre a 1 MHz: una cuenta = 1 us. Distancia [cm] = us / 58. */
static void bt(const char *s)
{
  HAL_UART_Transmit(&huart1, (uint8_t *)s, (uint16_t)strlen(s), 200);
}

static void us(uint16_t t)
{
  uint16_t t0 = (uint16_t)TIM1->CNT;
  while ((uint16_t)(TIM1->CNT - t0) < t) { }
}

static void hcsr04_disparar(void)
{
  eco_listo = 0;
  HAL_GPIO_WritePin(TRIG_GPIO_Port, TRIG_Pin, GPIO_PIN_SET);
  us(10);                                   /* pulso TRIG de 10 us */
  HAL_GPIO_WritePin(TRIG_GPIO_Port, TRIG_Pin, GPIO_PIN_RESET);
}
```

**`/* USER CODE BEGIN 2 */`**

```c
  HAL_TIM_Base_Start(&htim1);
  bt("\r\nSmartDose - prueba 5: HC-SR04 (TRIG=PB3, ECHO=PB4)\r\n");
  char linea[64];
  uint32_t t_med = HAL_GetTick();
  hcsr04_disparar();
```

**`/* USER CODE BEGIN 3 (dentro del while (1)) */`**

```c
    if (HAL_GetTick() - t_med >= 100U)      /* cada 100 ms: leer el eco anterior y disparar otro */
    {
      t_med += 100U;
      if (!eco_listo)
      {
        bt("Sin eco: revisa 5V, GND y el cable ECHO\r\n");
      }
      else if (eco_us > 25000U)
      {
        bt("Fuera de rango (> 4 m o sin obstaculo)\r\n");
      }
      else
      {
        uint32_t mm = (uint32_t)eco_us * 10U / 58U;
        snprintf(linea, sizeof linea, "Distancia: %lu.%lu cm  (eco %u us)\r\n",
                 (unsigned long)(mm / 10U), (unsigned long)(mm % 10U), (unsigned)eco_us);
        bt(linea);
      }
      hcsr04_disparar();
    }
```

**`/* USER CODE BEGIN 4 */`**

```c
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if (GPIO_Pin == ECHO_Pin)
  {
    uint16_t ahora = (uint16_t)TIM1->CNT;
    if (HAL_GPIO_ReadPin(ECHO_GPIO_Port, ECHO_Pin) == GPIO_PIN_SET)
    {
      eco_t0 = ahora;                       /* subida: empieza el eco */
    }
    else
    {
      eco_us = (uint16_t)(ahora - eco_t0);  /* bajada: la resta en 16 bits tolera el desborde */
      eco_listo = 1;
    }
  }
}
```

**Qué debes ver**
- **Placa real:** `Distancia: 23.4 cm (eco 1357 us)` cada 100 ms. Pon una caja a 10, 20
  y 50 cm y mide con una regla: el error debe ser de ±1 cm. Si no hay nada delante,
  sale `Fuera de rango`.
- **Proteus:** si usas el modelo *Ultrasonic Sensor* de TheEngineeringProjects, ese
  modelo **necesita su propio archivo .HEX** (el que viene con la librería) en su
  *Program File*.
  La distancia se ajusta con un potenciómetro en su *TestPin*. Sin ese archivo, el
  modelo no responde nunca.

| Falla | Causa probable | Cómo medirla |
|---|---|---|
| Siempre `Sin eco` | Sin 5 V en el módulo, ECHO sin conectar, o TRIG sin pulso | Osciloscopio: en PB3, un pulso de 10 µs cada 100 ms. En ECHO, un pulso de 0,1 a 25 ms después de cada TRIG |
| No hay pulso en PB3 | PB3 tomado por SWO/JTAG (SYS mal, o SWV activado en el depurador) | SYS → Debug = **Serial Wire**. Desactiva SWV en la configuración de depuración |
| Distancias el doble o la mitad | TIM1 no está a 1 MHz (prescaler ≠ 83) | Compara el ancho de ECHO en el osciloscopio con `eco … us` impreso: deben coincidir |
| Siempre ~650 cm o `Fuera de rango` | No hay superficie (el eco sale a 38 ms), o el objeto es blando o inclinado | Apunta a una pared plana |
| Lecturas que saltan | Fuente ruidosa (los motores), ondas que rebotan en la mesa | Mide el rizado de 5 V con el osciloscopio. Levanta el sensor |

---

## Prueba 6 · Motor 2 (PA4-PA7) a medio paso con TIM3

TIM3 interrumpe cada 0,5 ms. Hay un paso cada 4 ticks (**2 ms**) y la rampa arranca en
12 ticks (**6 ms**). Baja 0,5 ms cada 16 medios pasos y frena igual al final. Un periodo
después del último paso, **apaga las bobinas**.
En una simulación en el PC, 4096 medios pasos tardan **8,8 s** por vuelta (~6,8 rpm).
Un solo bloque de código sirve para los tres motores: solo cambias los `#define` del
principio.

**`/* USER CODE BEGIN Includes */`**

```c
#include <stdio.h>
#include <string.h>
```

**`/* USER CODE BEGIN PV */`**

```c
/* ===== Elige aqui que probar ===== */
#define MOTOR_PRUEBA  2      /* 1, 2 o 3                                          */
#define USAR_PWM_M1   0      /* solo motor 1: 0 = GPIO, 1 = PWM de TIM5 (20 kHz)  */
#define PWM_DUTY      4200U  /* 4200 = 100 % (ARR+1). Prueba 2940 = 70 %          */
#define MODO_LENTO    0      /* 1 = 200 ms por medio paso para ver los LED A-D    */

#if MODO_LENTO
#define PERIODO_MIN   400U   /* en ticks de 0.5 ms */
#define PERIODO_ARR   400U
#define VUELTA        16     /* dos ciclos de la secuencia, para mirar los LED */
#else
#define PERIODO_MIN   4U     /* 4 x 0.5 ms = 2 ms por medio paso  */
#define PERIODO_ARR   12U    /* 12 x 0.5 ms = 6 ms al arrancar    */
#define VUELTA        4096   /* medios pasos por vuelta del 28BYJ-48 */
#endif
#define RAMPA_PASOS   16U    /* cada 16 medios pasos se baja 0.5 ms */

static volatile uint32_t m_faltan = 0, m_hechos = 0;
static volatile uint16_t m_ticks = 0, m_periodo = PERIODO_ARR;
static volatile uint8_t  m_fase = 0, m_apagar = 0;
static volatile int8_t   m_dir = 1;
```

**`/* USER CODE BEGIN 0 */`**

```c
/* PRUEBAS 6, 7 y 8: motores 28BYJ-48 + ULN2003 a medio paso, tick de TIM3 = 0.5 ms */
static void bt(const char *s)
{
  HAL_UART_Transmit(&huart1, (uint8_t *)s, (uint16_t)strlen(s), 200);
}

/* Pines IN1..IN4 de cada motor (esquematico fijo) */
static GPIO_TypeDef *const m_puerto[3][4] = {
  { GPIOA, GPIOA, GPIOA, GPIOA },                       /* M1: PA3 PA2 PA1 PA0  */
  { GPIOA, GPIOA, GPIOA, GPIOA },                       /* M2: PA4 PA5 PA6 PA7  */
  { GPIOB, GPIOB, GPIOB, GPIOB },                       /* M3: PB0 PB1 PB2 PB10 */
};
static const uint16_t m_pin[3][4] = {
  { GPIO_PIN_3, GPIO_PIN_2, GPIO_PIN_1, GPIO_PIN_0 },
  { GPIO_PIN_4, GPIO_PIN_5, GPIO_PIN_6, GPIO_PIN_7 },
  { GPIO_PIN_0, GPIO_PIN_1, GPIO_PIN_2, GPIO_PIN_10 },
};
#if USAR_PWM_M1
/* Motor 1 con PWM: IN1=PA3=CH4, IN2=PA2=CH3, IN3=PA1=CH2, IN4=PA0=CH1 */
static const uint32_t m1_canal[4] = { TIM_CHANNEL_4, TIM_CHANNEL_3, TIM_CHANNEL_2, TIM_CHANNEL_1 };
#endif

/* Medio paso: IN1, IN1+IN2, IN2, IN2+IN3, IN3, IN3+IN4, IN4, IN4+IN1 (bit0 = IN1) */
static const uint8_t medio_paso[8] = { 0x1, 0x3, 0x2, 0x6, 0x4, 0xC, 0x8, 0x9 };

static void m_bobinas(uint8_t patron)
{
  const int m = MOTOR_PRUEBA - 1;
  for (int i = 0; i < 4; i++)
  {
    uint32_t on = (patron >> i) & 1U;
#if USAR_PWM_M1
    if (m == 0) { __HAL_TIM_SET_COMPARE(&htim5, m1_canal[i], on ? PWM_DUTY : 0U); continue; }
#endif
    m_puerto[m][i]->BSRR = on ? m_pin[m][i] : ((uint32_t)m_pin[m][i] << 16);
  }
}

#if MOTOR_PRUEBA == 1 && !USAR_PWM_M1
/* El .ioc deja PA0-PA3 en TIM5 (funcion alternativa): para GPIO hay que reconfigurarlos */
static void m1_a_gpio(void)
{
  GPIO_InitTypeDef g = {0};
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3, GPIO_PIN_RESET);
  g.Pin   = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3;
  g.Mode  = GPIO_MODE_OUTPUT_PP;
  g.Pull  = GPIO_NOPULL;
  g.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &g);
}
#endif

/* Se llama desde la interrupcion de TIM3 cada 0.5 ms */
static void motor_tick(void)
{
  if (m_faltan == 0U)
  {
    /* un periodo despues del ultimo paso se apagan las bobinas (reposo frio) */
    if (m_apagar && ++m_ticks >= PERIODO_ARR) { m_bobinas(0); m_apagar = 0; }
    return;
  }
  if (++m_ticks < m_periodo) return;
  m_ticks = 0;
  m_fase = (uint8_t)((m_fase + (m_dir > 0 ? 1U : 7U)) & 7U);
  m_bobinas(medio_paso[m_fase]);
  m_hechos++;
  m_faltan--;
  /* rampa trapezoidal: arranca en 6 ms, baja hasta 2 ms y frena al final */
  uint32_t borde = (m_hechos < m_faltan) ? m_hechos : m_faltan;
  uint32_t baja  = borde / RAMPA_PASOS;
  m_periodo = (baja + PERIODO_MIN >= PERIODO_ARR) ? PERIODO_MIN : (uint16_t)(PERIODO_ARR - baja);
  if (m_faltan == 0U) m_apagar = 1;
}

static void motor_mover(int32_t medios_pasos)
{
  HAL_NVIC_DisableIRQ(TIM3_IRQn);
  m_dir     = (medios_pasos >= 0) ? 1 : -1;
  m_faltan  = (uint32_t)((medios_pasos >= 0) ? medios_pasos : -medios_pasos);
  m_hechos  = 0;
  m_ticks   = 0;
  m_periodo = PERIODO_ARR;
  m_apagar  = 0;
  m_bobinas(medio_paso[m_fase]);            /* energiza la fase actual antes de arrancar */
  HAL_NVIC_EnableIRQ(TIM3_IRQn);
}

static uint8_t motor_ocupado(void) { return (m_faltan != 0U) || m_apagar; }
```

**`/* USER CODE BEGIN 2 */`**

```c
#if MOTOR_PRUEBA == 1 && USAR_PWM_M1
  for (int i = 0; i < 4; i++)
  {
    __HAL_TIM_SET_COMPARE(&htim5, m1_canal[i], 0U);
    HAL_TIM_PWM_Start(&htim5, m1_canal[i]);
  }
#elif MOTOR_PRUEBA == 1
  m1_a_gpio();
#endif
  HAL_TIM_Base_Start_IT(&htim3);
  char linea[64];
  snprintf(linea, sizeof linea, "\r\nSmartDose - prueba motor %d (%s)\r\n", MOTOR_PRUEBA,
           (MOTOR_PRUEBA == 1 && USAR_PWM_M1) ? "PWM TIM5" : "GPIO");
  bt(linea);
```

**`/* USER CODE BEGIN 3 (dentro del while (1)) */`**

```c
    bt("Vuelta horaria...\r\n");
    motor_mover(+VUELTA);
    while (motor_ocupado()) { }
    HAL_Delay(1000);
    bt("Vuelta antihoraria...\r\n");
    motor_mover(-VUELTA);
    while (motor_ocupado()) { }
    HAL_Delay(1000);
```

**`/* USER CODE BEGIN 4 */`**

```c
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM3) motor_tick();
}
```

**Qué debes ver**
- **Placa real:** una vuelta lenta en un sentido (~8,8 s), una pausa de 1 s, una vuelta
  en el otro sentido, y así sucesivamente. Los 4 LED A-D del módulo ULN2003 parpadean.
  En la pausa están **todos apagados** y el motor no se calienta.
- **Proteus:** el MOTOR-STEPPER gira. Revisa sus propiedades: **Nominal Voltage = 5 V**.
  El *Step Angle* define cuánto gira el eje dibujado por cada medio paso. Proteus no
  simula la reductora del 28BYJ-48: con el ángulo del rotor (11,25°) verás **32 vueltas
  del eje** por cada 4096 medios pasos. Si quieres ver una sola vuelta, pon
  Step Angle = 360/2048 ≈ 0,176°. En el ULN2003A, el pin **COM va a +5 V**, igual que el
  común (cable rojo) del motor.

| Falla | Causa probable | Cómo medirla |
|---|---|---|
| **Zumba o vibra sin girar** | Secuencia en mal orden (IN2/IN3 cruzados en el cableado) **o demasiado rápido** | Pon `MODO_LENTO 1`: 200 ms por paso. Los LED deben encenderse A, AB, B, BC, C, CD, D, DA. Si no siguen ese orden, el cableado está cruzado |
| Gira poco y retrocede, o va a tirones | Un par de bobinas invertido | Igual que arriba, con `MODO_LENTO 1` |
| No hace nada y los LED tampoco | ULN2003 sin 5 V o sin GND común, o TIM3 no interrumpe | Multímetro: 5 V en el ULN. Breakpoint en `HAL_TIM_PeriodElapsedCallback` |
| LED bien pero el motor no se mueve | Conector del motor flojo, o fuente que se cae | Mide 5 V en el ULN **mientras gira**: si baja de ~4,5 V, el LM2596 no da la corriente (hasta ~200 mA por motor) |
| Motor caliente parado | Bobinas que quedan encendidas en reposo | Con el multímetro en IN1-IN4 parado: deben marcar 0 V |
| En Proteus va muy lento | 2000 interrupciones/s cargan la simulación | Normal. Mira la carga de CPU de Proteus |

---

## Prueba 7 · Motor 3 (PB0, PB1, PB2, PB10)

Es el **mismo código** de la prueba 6. Solo cambia esta línea:

```c
#define MOTOR_PRUEBA  3      /* 1, 2 o 3 */
```

Qué ver, las fallas y Proteus: igual que en la prueba 6. Particularidades:
- PB2 es **BOOT1** en la Black Pill. Solo importa si arrancas con BOOT0 = 1. Con el
  ULN2003 conectado no hay problema.
- En este encapsulado de 48 pines no existe PB11 (ese pin es VCAP1): después de PB2
  sigue PB10. Comprueba que IN4 vaya a PB10.

---

## Prueba 8 · Motor 1 (PA0-PA3)

### 8A. Como GPIO

El `.ioc` deja PA0-PA3 como **TIM5_CH1..CH4** (función alternativa), así que escribir
en `BSRR` no los mueve. `m1_a_gpio()` los vuelve a configurar como salida push-pull
después de `MX_TIM5_Init()`. Usa el código de la prueba 6 con:

```c
#define MOTOR_PRUEBA  1
#define USAR_PWM_M1   0
```

### 8B. Opcional: con PWM de TIM5 (20 kHz)

Los pines se quedan en TIM5. Cada bobina "encendida" recibe `PWM_DUTY` en su CCR y cada
bobina apagada recibe 0. `PWM_DUTY = 4200` es el 100 % (CCR = ARR+1). Con 2940 (70 %)
baja la corriente y el calor, pero también el par.

```c
#define MOTOR_PRUEBA  1
#define USAR_PWM_M1   1
#define PWM_DUTY      4200U   /* luego prueba 2940U */
```

Mapeo de canales: IN1 = PA3 = **CH4**, IN2 = PA2 = **CH3**, IN3 = PA1 = **CH2**, IN4 = PA0 = **CH1**.

**Qué debes ver:** igual que en la prueba 6. En 8B, el osciloscopio en IN1-IN4 debe
mostrar 20 kHz con el ciclo útil elegido mientras la bobina está activa.

| Falla | Causa probable | Cómo medirla |
|---|---|---|
| 8A no se mueve, pero el motor 2 sí funcionaba | No se llamó a `m1_a_gpio()` (pines aún en TIM5) | Multímetro en PA3 con `MODO_LENTO 1`: debe alternar 0/3,3 V |
| Se mueve solo a veces o hace cosas raras | Pulsaste el botón **KEY** (PA0) | No lo toques durante la prueba |
| 8B: motor sin fuerza | Ciclo útil bajo | Sube `PWM_DUTY` a 4200 |
| 8B: zumbido agudo | PWM audible por la bobina (muy raro a 20 kHz) | Osciloscopio: confirma 20 kHz (ARR = 4199, PSC = 0) |
| 8B en Proteus muy lento | 4 canales a 20 kHz son mucho para la simulación | En Proteus usa 8A |

---

## Prueba 9 · RTC con LSE 32,768 kHz

El `.ioc` no tiene RTC, así que se maneja por registros. La prueba:
1. Si el RTC ya corría con el LSE y la hora estaba puesta (marca en `BKP0R`), lo deja
   como está. Así compruebas que la hora **sobrevive a un reset**.
2. Si no, reinicia el dominio de respaldo, enciende el LSE y espera hasta 5 s. Luego
   pone la hora de compilación (`__TIME__`).
3. Si el LSE no arranca, usa el **LSI** (~32 kHz, impreciso) para que la prueba siga
   mostrando algo, y lo avisa.

Con `SALIDA_512HZ 1`, el RTC saca **512 Hz por PC13** si el reloj es el LSE, o 250 Hz si
es el LSI. Es la forma correcta de medir el cristal: sondear PC14/PC15 directamente le
cambia la carga y lo puede detener.

**`/* USER CODE BEGIN Includes */`**

```c
#include <stdio.h>
#include <string.h>
```

**`/* USER CODE BEGIN PV */`**

```c
#define SALIDA_512HZ 0       /* 1 = saca 512 Hz por PC13 (RTC_AF1) para medir el LSE */
#define RTC_MARCA    0x5D0CU /* en BKP0R: "la hora ya se puso"                       */
```

**`/* USER CODE BEGIN 0 */`**

```c
/* PRUEBA 9: RTC con LSE 32.768 kHz (PC14/PC15), manejado por registros.
 * El .ioc no tiene RTC: no se usa el modulo HAL RTC. */
static void bt(const char *s)
{
  HAL_UART_Transmit(&huart1, (uint8_t *)s, (uint16_t)strlen(s), 200);
}

static uint32_t a_bcd(uint32_t v)  { return ((v / 10U) << 4) | (v % 10U); }
static uint32_t de_bcd(uint32_t b) { return ((b >> 4) & 0xFU) * 10U + (b & 0xFU); }

static void rtc_desbloquear(void) { RTC->WPR = 0xCAU; RTC->WPR = 0x53U; }
static void rtc_bloquear(void)    { RTC->WPR = 0xFFU; }

/* Tras un reset o tras escribir la hora hay que esperar RSF antes de leer TR/DR */
static void rtc_esperar_rsf(void)
{
  rtc_desbloquear();
  RTC->ISR &= ~(RTC_ISR_INIT | RTC_ISR_RSF);
  rtc_bloquear();
  uint32_t t0 = HAL_GetTick();
  while (!(RTC->ISR & RTC_ISR_RSF) && (HAL_GetTick() - t0) < 100U) { }
}

/* Devuelve: 2 = ya corria con LSE (hora conservada), 1 = LSE nuevo,
 *           0 = sin LSE, usando LSI (~32 kHz, impreciso), -1 = RTC no responde */
static int rtc_arrancar(void)
{
  __HAL_RCC_PWR_CLK_ENABLE();
  PWR->CR |= PWR_CR_DBP;                    /* permite escribir el dominio de respaldo */

  uint32_t bdcr = RCC->BDCR;
  if ((bdcr & RCC_BDCR_RTCEN) && (bdcr & RCC_BDCR_LSERDY) &&
      (bdcr & RCC_BDCR_RTCSEL) == RCC_BDCR_RTCSEL_0 && RTC->BKP0R == RTC_MARCA)
  {
    rtc_esperar_rsf();
    return 2;
  }

  RCC->BDCR |= RCC_BDCR_BDRST;              /* empieza de cero (RTCSEL solo cambia asi) */
  RCC->BDCR &= ~RCC_BDCR_BDRST;
  RCC->BDCR |= RCC_BDCR_LSEON;
  uint32_t t0 = HAL_GetTick();
  while (!(RCC->BDCR & RCC_BDCR_LSERDY) && (HAL_GetTick() - t0) < 5000U) { }

  int r;
  uint32_t prediv_s;
  if (RCC->BDCR & RCC_BDCR_LSERDY)
  {
    RCC->BDCR |= RCC_BDCR_RTCSEL_0;         /* RTCCLK = LSE */
    prediv_s = 255U;                        /* 32768 / 128 / 256 = 1 Hz */
    r = 1;
  }
  else
  {
    RCC->BDCR &= ~RCC_BDCR_LSEON;
    RCC->CSR |= RCC_CSR_LSION;
    t0 = HAL_GetTick();
    while (!(RCC->CSR & RCC_CSR_LSIRDY) && (HAL_GetTick() - t0) < 10U) { }
    RCC->BDCR |= RCC_BDCR_RTCSEL_1;         /* RTCCLK = LSI */
    prediv_s = 249U;                        /* 32000 / 128 / 250 = 1 Hz (aprox.) */
    r = 0;
  }
  RCC->BDCR |= RCC_BDCR_RTCEN;

  /* Pone la hora de compilacion (__TIME__ = "hh:mm:ss") */
  const char *h = __TIME__;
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
  RTC->PRER = prediv_s;                     /* dos escrituras, como pide el manual */
  RTC->PRER |= 127U << 16;
  RTC->TR = (a_bcd(hh) << 16) | (a_bcd(mm) << 8) | a_bcd(ss);
  RTC->DR = 0x00268101U;                    /* 01/01/2026 jueves (la fecha no se usa) */
  RTC->CR &= ~RTC_CR_FMT;                   /* 24 h */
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
```

**`/* USER CODE BEGIN 2 */`**

```c
  bt("\r\nSmartDose - prueba 9: RTC\r\n");
  int rtc = rtc_arrancar();
  const char *fuente = (rtc >= 1) ? "LSE" : (rtc == 0) ? "LSI" : "ninguna";
  bt(rtc == 2 ? "RTC ya corria con LSE: hora conservada tras el reset\r\n" :
     rtc == 1 ? "LSE arranco: hora puesta a la de compilacion\r\n" :
     rtc == 0 ? "LSE NO arranco en 5 s: usando LSI (impreciso)\r\n" :
                "RTC no responde (no entra en modo INIT)\r\n");
#if SALIDA_512HZ
  rtc_desbloquear();
  RTC->CR |= RTC_CR_COE;                    /* 512 Hz con LSE, 250 Hz con LSI, en PC13 */
  rtc_bloquear();
#endif
  char linea[48];
  uint8_t hh, mm, ss, ss_antes = 99;
```

**`/* USER CODE BEGIN 3 (dentro del while (1)) */`**

```c
    if (rtc >= 0)
    {
      rtc_leer(&hh, &mm, &ss);
      if (ss != ss_antes)                   /* imprime solo cuando cambia el segundo */
      {
        ss_antes = ss;
        snprintf(linea, sizeof linea, "%02u:%02u:%02u  [%s]\r\n", hh, mm, ss, fuente);
        bt(linea);
      }
    }
    HAL_Delay(50);
```

**Qué debes ver**
- **Placa real:** `LSE arranco: hora puesta…` y luego una línea por segundo:
  `14:03:27 [LSE]`. Pulsa NRST: debe decir `RTC ya corria con LSE: hora conservada` y
  seguir con la hora correcta, sin volver a la de compilación.
- **Proteus:** según tu propio `reloj.c`, **el LSE no arranca en Proteus**. Lo esperable
  es `LSE NO arranco en 5 s: usando LSI` después de 5 s de simulación. No sé con
  seguridad si el modelo F401 de Proteus simula el RTC con el LSI. Si la hora no avanza
  o sale `RTC no responde`, es una limitación del simulador. Esta prueba se valida en la
  placa.

| Falla | Causa probable | Cómo medirla |
|---|---|---|
| `LSE NO arranco` en la placa real | Cristal o condensadores dañados, PC14/PC15 usados como GPIO, o soldadura. El F401 no tiene modo de alto consumo para el LSE (LSEMOD es solo del F411): si el cristal no arranca, es un problema de hardware | `SALIDA_512HZ 1` y frecuencímetro (o el modo Hz del multímetro) en PC13: 250 Hz = LSI, nada = RTC detenido |
| La hora vuelve a la de compilación con cada reset | Se reinicia el dominio de respaldo en cada arranque | Comprueba que `BKP0R` conserve `0x5D0C` (ventana de memoria del depurador) |
| Pierde la hora al desconectar la alimentación | No hay pila en VBAT (normal en la Black Pill) | Esperado sin pila |
| Adelanta o atrasa varios s/día | Cristal fuera de tolerancia | Mide PC13 con frecuencímetro: 512,000 Hz ± 0,01 |
| Avanza unos 2 % más rápido o más lento | Está corriendo con LSI | El mensaje de arranque lo dice |

---

## Prueba 10 · Integrada (todo junto)

- TIM1: base de µs. TIM3: los 3 motores a la vez, cada uno con su rampa. EXTI4: eco.
  EXTI14: FC-51. USART1 + DMA: comandos. RTC: hora. I2C por software: LCD.
  IWDG: ~2 s.
- Comandos por Bluetooth: **`M1`**, **`M2`**, **`M3`** dan una vuelta al motor
  indicado. **`E`** devuelve el estado.
- Al terminar cada motor, informa cuántos eventos vio el FC-51 durante la vuelta. Es lo
  mismo que hará el dispensador para comprobar que cayó la pastilla.
- LCD fila 1: `hh:mm:ss  123cm`. Fila 2: `IR:LIB M:-2-` (los motores en marcha).
- El IWDG se arranca **después** del RTC. Si no, la espera de hasta 5 s del LSE lo
  dispararía. Si el reset anterior fue por el watchdog, lo avisa al arrancar.

**`/* USER CODE BEGIN Includes */`**

```c
#include <stdio.h>
#include <string.h>
```

**`/* USER CODE BEGIN PV */`**

```c
#define USAR_IWDG    1       /* 0 si en Proteus el MCU se reinicia solo          */
#define VUELTA       4096    /* medios pasos por vuelta del 28BYJ-48             */
#define PERIODO_MIN  4U      /* 2 ms por medio paso (ticks de 0.5 ms)            */
#define PERIODO_ARR  12U     /* 6 ms al arrancar                                 */
#define RAMPA_PASOS  16U
#define RTC_MARCA    0x5D0CU
#define RX_TAM       32

/* Bluetooth */
static uint8_t  rx_dma[RX_TAM];
static char     rx_cmd[RX_TAM + 1];
static volatile uint16_t rx_len = 0;
/* HC-SR04 */
static volatile uint16_t eco_t0 = 0, eco_us = 0;
static volatile uint8_t  eco_listo = 0;
/* FC-51 */
static volatile uint32_t fc_eventos = 0, fc_ultimo_ms = 0;
/* Motores (indice 0 = motor 1) */
static volatile uint32_t m_faltan[3], m_hechos[3];
static volatile uint16_t m_ticks[3], m_periodo[3];
static volatile uint8_t  m_fase[3], m_apagar[3];
static volatile int8_t   m_dir[3];
/* LCD */
static uint8_t lcd_dir = 0;
```

**`/* USER CODE BEGIN 0 */`**

```c
/* PRUEBA 10: todo junto. Comandos por Bluetooth: M1, M2, M3 (una vuelta), E (estado) */

/* ---------- utilidades ---------- */
static void bt(const char *s)
{
  HAL_UART_Transmit(&huart1, (uint8_t *)s, (uint16_t)strlen(s), 200);
}

static void us(uint16_t t)
{
  uint16_t t0 = (uint16_t)TIM1->CNT;
  while ((uint16_t)(TIM1->CNT - t0) < t) { }
}

/* ---------- Bluetooth: recepcion por DMA + IDLE ---------- */
static void rx_armar(void)
{
  HAL_UARTEx_ReceiveToIdle_DMA(&huart1, rx_dma, RX_TAM);
  __HAL_DMA_DISABLE_IT(huart1.hdmarx, DMA_IT_HT);
}

/* ---------- I2C por software + LCD (igual que la prueba 3) ---------- */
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
/* Escribe una fila completa (rellena con espacios hasta 16 columnas) */
static void lcd_fila(uint8_t fila, const char *s)
{
  lcd_cmd(fila ? 0xC0U : 0x80U);
  for (int i = 0; i < 16; i++) lcd_byte((uint8_t)(*s ? *s++ : ' '), LCD_RS);
}

/* ---------- HC-SR04 ---------- */
static void hcsr04_disparar(void)
{
  eco_listo = 0;
  HAL_GPIO_WritePin(TRIG_GPIO_Port, TRIG_Pin, GPIO_PIN_SET);
  us(10);
  HAL_GPIO_WritePin(TRIG_GPIO_Port, TRIG_Pin, GPIO_PIN_RESET);
}

/* ---------- Motores ---------- */
static GPIO_TypeDef *const m_puerto[3][4] = {
  { GPIOA, GPIOA, GPIOA, GPIOA }, { GPIOA, GPIOA, GPIOA, GPIOA }, { GPIOB, GPIOB, GPIOB, GPIOB } };
static const uint16_t m_pin[3][4] = {
  { GPIO_PIN_3, GPIO_PIN_2, GPIO_PIN_1, GPIO_PIN_0 },     /* M1 IN1..IN4 */
  { GPIO_PIN_4, GPIO_PIN_5, GPIO_PIN_6, GPIO_PIN_7 },     /* M2 */
  { GPIO_PIN_0, GPIO_PIN_1, GPIO_PIN_2, GPIO_PIN_10 } };  /* M3 */
static const uint8_t medio_paso[8] = { 0x1, 0x3, 0x2, 0x6, 0x4, 0xC, 0x8, 0x9 };

static void m_bobinas(int m, uint8_t patron)
{
  for (int i = 0; i < 4; i++)
    m_puerto[m][i]->BSRR = ((patron >> i) & 1U) ? m_pin[m][i] : ((uint32_t)m_pin[m][i] << 16);
}

static void m1_a_gpio(void)
{
  GPIO_InitTypeDef g = {0};
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3, GPIO_PIN_RESET);
  g.Pin   = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3;
  g.Mode  = GPIO_MODE_OUTPUT_PP;
  g.Pull  = GPIO_NOPULL;
  g.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &g);
}

static void motor_tick(int m)
{
  if (m_faltan[m] == 0U)
  {
    if (m_apagar[m] && ++m_ticks[m] >= PERIODO_ARR) { m_bobinas(m, 0); m_apagar[m] = 0; }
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
  m_periodo[m] = (baja + PERIODO_MIN >= PERIODO_ARR) ? PERIODO_MIN : (uint16_t)(PERIODO_ARR - baja);
  if (m_faltan[m] == 0U) m_apagar[m] = 1;
}

static void motor_mover(int m, int32_t medios_pasos)
{
  HAL_NVIC_DisableIRQ(TIM3_IRQn);
  m_dir[m]     = (medios_pasos >= 0) ? 1 : -1;
  m_faltan[m]  = (uint32_t)((medios_pasos >= 0) ? medios_pasos : -medios_pasos);
  m_hechos[m]  = 0;
  m_ticks[m]   = 0;
  m_periodo[m] = PERIODO_ARR;
  m_apagar[m]  = 0;
  m_bobinas(m, medio_paso[m_fase[m]]);
  HAL_NVIC_EnableIRQ(TIM3_IRQn);
}

static uint8_t motor_ocupado(int m) { return (m_faltan[m] != 0U) || m_apagar[m]; }

/* ---------- RTC (igual que la prueba 9, sin la salida de 512 Hz) ---------- */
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
  const char *h = __TIME__;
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
  (void)RTC->DR;
  *h = (uint8_t)de_bcd((tr >> 16) & 0x3FU);
  *m = (uint8_t)de_bcd((tr >> 8) & 0x7FU);
  *s = (uint8_t)de_bcd(tr & 0x7FU);
}

/* ---------- Watchdog IWDG ~2 s (LSI 32 kHz / 32 = 1 cuenta por ms) ---------- */
static void iwdg_iniciar(void)
{
  __HAL_DBGMCU_FREEZE_IWDG();               /* se detiene al pausar con el depurador */
  IWDG->KR  = 0xCCCCU;                      /* arranca (ya no se puede parar) */
  IWDG->KR  = 0x5555U;                      /* permite escribir PR y RLR      */
  IWDG->PR  = IWDG_PR_PR_1 | IWDG_PR_PR_0;  /* LSI / 32                       */
  IWDG->RLR = 2000U;
  uint32_t t0 = HAL_GetTick();
  while (IWDG->SR != 0U && (HAL_GetTick() - t0) < 50U) { }
  IWDG->KR  = 0xAAAAU;
}
```

**`/* USER CODE BEGIN 2 */`**

```c
  HAL_TIM_Base_Start(&htim1);
  m1_a_gpio();
  HAL_TIM_Base_Start_IT(&htim3);
  char linea[64], f0[24], f1[24];
  bt("\r\n== SmartDose: prueba integrada ==\r\n");
  if (RCC->CSR & RCC_CSR_IWDGRSTF) bt("AVISO: el reset anterior fue por WATCHDOG\r\n");
  __HAL_RCC_CLEAR_RESET_FLAGS();

  int rtc = rtc_arrancar();                 /* antes del IWDG: el LSE puede tardar 5 s */
  bt(rtc == 2 ? "RTC: ya corria con LSE\r\n" : rtc == 1 ? "RTC: LSE OK\r\n" :
     rtc == 0 ? "RTC: sin LSE, usando LSI\r\n" : "RTC: no responde\r\n");

  if (i2c_ping(0x27)) lcd_dir = 0x27; else if (i2c_ping(0x3F)) lcd_dir = 0x3F;
  if (lcd_dir) lcd_init(); else bt("LCD: no responde en 0x27 ni 0x3F\r\n");

  rx_armar();
  bt("Comandos: M1, M2, M3 (una vuelta), E (estado)\r\n");
#if USAR_IWDG
  iwdg_iniciar();
#endif
  uint32_t t_eco = HAL_GetTick(), t_lcd = t_eco;
  uint32_t dist_cm = 0, fc_al_iniciar[3] = {0};
  uint8_t  ocupado_antes[3] = {0}, hh = 0, mm = 0, ss = 0;
  hcsr04_disparar();
```

**`/* USER CODE BEGIN 3 (dentro del while (1)) */`**

```c
#if USAR_IWDG
    IWDG->KR = 0xAAAAU;                     /* alimentar el watchdog */
#endif
    uint32_t ahora = HAL_GetTick();

    /* 1) Comandos por Bluetooth */
    if (rx_len != 0U)
    {
      char c0 = rx_cmd[0], c1 = rx_cmd[1];
      if ((c0 == 'M' || c0 == 'm') && c1 >= '1' && c1 <= '3')
      {
        int m = c1 - '1';
        if (motor_ocupado(m)) snprintf(linea, sizeof linea, "M%d ocupado\r\n", m + 1);
        else
        {
          fc_al_iniciar[m] = fc_eventos;
          motor_mover(m, VUELTA);
          snprintf(linea, sizeof linea, "M%d: dispensando...\r\n", m + 1);
        }
        bt(linea);
      }
      else if (c0 == 'E' || c0 == 'e')
      {
        snprintf(linea, sizeof linea, "%02u:%02u:%02u dist=%lucm IR=%s eventosIR=%lu\r\n",
                 hh, mm, ss, (unsigned long)dist_cm,
                 HAL_GPIO_ReadPin(FC51_GPIO_Port, FC51_Pin) ? "LIBRE" : "OBSTRUIDO",
                 (unsigned long)fc_eventos);
        bt(linea);
      }
      else bt("Comando desconocido. Usa M1, M2, M3 o E\r\n");
      rx_len = 0;
    }

    /* 2) HC-SR04 cada 100 ms */
    if (ahora - t_eco >= 100U)
    {
      t_eco = ahora;
      dist_cm = (eco_listo && eco_us <= 25000U) ? (uint32_t)eco_us / 58U : 999U;
      hcsr04_disparar();
    }

    /* 3) Aviso al terminar cada motor, con lo que vio el FC-51 */
    for (int m = 0; m < 3; m++)
    {
      uint8_t ocupado = motor_ocupado(m);
      if (ocupado_antes[m] && !ocupado)
      {
        snprintf(linea, sizeof linea, "M%d listo. FC-51 conto %lu eventos\r\n", m + 1,
                 (unsigned long)(fc_eventos - fc_al_iniciar[m]));
        bt(linea);
      }
      ocupado_antes[m] = ocupado;
    }

    /* 4) LCD cada 500 ms: hora + distancia / IR + motores */
    if (ahora - t_lcd >= 500U)
    {
      t_lcd = ahora;
      if (rtc >= 0) rtc_leer(&hh, &mm, &ss);
      if (lcd_dir)
      {
        snprintf(f0, sizeof f0, "%02u:%02u:%02u  %3lucm", hh, mm, ss, (unsigned long)dist_cm);
        snprintf(f1, sizeof f1, "IR:%s M:%c%c%c",
                 HAL_GPIO_ReadPin(FC51_GPIO_Port, FC51_Pin) ? "LIB" : "OBS",
                 motor_ocupado(0) ? '1' : '-', motor_ocupado(1) ? '2' : '-', motor_ocupado(2) ? '3' : '-');
        lcd_fila(0, f0);
        lcd_fila(1, f1);
      }
    }
```

**`/* USER CODE BEGIN 4 */`**

```c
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
    if (t - fc_ultimo_ms >= 20U) fc_eventos++;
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

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
  if (huart->Instance != USART1) return;
  if (rx_len == 0U && Size > 0U)
  {
    memcpy(rx_cmd, rx_dma, Size);
    rx_cmd[Size] = '\0';
    rx_len = Size;
  }
  rx_armar();
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1) rx_armar();
}
```

**Qué debes ver**
- **Placa real:** al arrancar, el mensaje de RTC y la lista de comandos. La LCD muestra
  la hora, que avanza, y la distancia, que cambia al mover la mano. Envía `M2`: llega
  `M2: dispensando...`, el motor 2 gira 8,8 s, la fila 2 muestra `M:-2-` y al terminar
  llega `M2 listo. FC-51 conto N eventos`. Envía `M1` y `M3` juntos: giran los dos a la
  vez. `E` devuelve una línea con todo.
- **Proteus:** igual, pero más lento que el tiempo real. Si el MCU se reinicia cada
  ~2 s, pon `USAR_IWDG 0`. No sé si Proteus simula bien el IWDG, y si la simulación va
  lenta el watchdog puede vencer.

| Falla | Causa probable | Cómo medirla |
|---|---|---|
| Se reinicia solo (aparece `AVISO: … WATCHDOG`) | Algo bloquea el lazo más de 2 s | Desactiva partes una a una. Con el depurador, el IWDG se congela al pausar |
| Funciona cada parte por separado pero no juntas | Prioridades del NVIC mal (p. ej. SysTick 15) | Revisa la tabla de NVIC de la Parte A |
| Al girar 2 o 3 motores, la LCD se borra o el MCU se reinicia | Caída de 5 V: el LM2596 no da ~0,6 A | Osciloscopio en 5 V con los 3 motores: no debe bajar de 4,75 V. Ajusta el LM2596 y usa un buen cable de GND |
| La distancia salta cuando giran los motores | Ruido de la fuente en el HC-SR04 | Condensador de 100 µF + 100 nF junto al HC-SR04 (no cambia el esquema lógico) |
| Los comandos no responden | Mismo caso que en la prueba 2B | Prueba 2B |

---

## Orden recomendado y criterio para avanzar

| # | Prueba | Avanza cuando… |
|---|---|---|
| 1 | Reloj + LED | 10 parpadeos = 10 s y PA8 = 16,8 MHz |
| 2 | HC-06 | Eco correcto en 2A y en 2B, con `errores = 0` |
| 3 | LCD | El escáner encuentra 0x27 (o 0x3F) y se ven "Hola" y el contador |
| 4 | FC-51 | Una pasada = 1 evento |
| 5 | HC-SR04 | ±1 cm contra una regla a 10, 20 y 50 cm |
| 6 | Motor 2 | Vuelta completa en los dos sentidos, frío en reposo |
| 7 | Motor 3 | Igual |
| 8 | Motor 1 | 8A igual; 8B opcional |
| 9 | RTC | Hora que sobrevive al NRST (en la placa real) |
| 10 | Integrada | Comandos, LCD y los 3 motores durante 10 min sin reinicios |
