# SmartDose · Parte A: configuración de STM32CubeMX (STM32F401CC)

Esta guía deja un `.ioc` igual al de `SMARTDOSE_proyecto.ioc`, ya migrado a F401CC.
Todos los valores de esta guía se verificaron contra ese archivo.

## 0. Qué cambia respecto a tu descripción original (100 MHz)

El **F401 tiene un máximo de 84 MHz**. Si pones PLLN=200 y /P=2, CubeMX marca el
reloj en rojo y no deja generar código. Por eso todo lo que dependía de los 100 MHz se
recalcula para 84 MHz. Los pines, los periféricos y las prioridades no cambian.

| Parámetro | Antes (100 MHz) | **Ahora (F401CC, 84 MHz)** | Resultado |
|---|---|---|---|
| PLLM / PLLN / PLLP / PLLQ | 16 / 200 / 2 / 4 | **16 / 336 / 4 / 7** | SYSCLK = 84 MHz, 48 MHz en Q |
| APB1 / APB2 | 50 / 100 MHz | **42 / 84 MHz** | Los timers de los dos buses van a 84 MHz |
| Escala del regulador | Scale 1 | **Scale 2** | Scale 2 llega hasta 84 MHz en el F401 |
| Latencia de Flash | 3 WS | **2 WS** | (CubeMX la calcula solo) |
| TIM1 Prescaler | 99 | **83** | 84 MHz / 84 = 1 MHz → 1 cuenta = 1 µs |
| TIM3 Prescaler / Period | 99 / 499 | **83 / 499** | 1 MHz / 500 = 2 kHz → tick de 0,5 ms |
| TIM5 Period | 4999 | **4199** | 84 MHz / 4200 = 20 kHz |
| Linker | `STM32F411xx_FLASH.ld` recortado a mano | **STM32F401xx_FLASH.ld, 64K/256K** | Es la memoria real del F401CC, no hay que recortar nada |

La placa real y el modelo de Proteus son el mismo chip, **STM32F401CCU6** (256K de
Flash, 64K de RAM), así que el mismo `.elf` corre en los dos sin cambios.

> **Estado actual:** `Prueba_componentes.ioc` ya tiene esta configuración. Es una copia
> de `SMARTDOSE_proyecto.ioc` con el nombre cambiado. El `.ioc` vacío anterior está en
> `Prueba_componentes_vacio.ioc.bak`. Usa esta guía como lista de verificación, o para
> rehacerlo desde cero.

---

## 1. Pinout & Configuration → System Core → SYS

| Campo | Valor |
|---|---|
| Debug | **Serial Wire** (PA13 = SWDIO, PA14 = SWCLK en verde) |
| Timebase Source | **SysTick** |

**Trampa:** no elijas *Trace Asynchronous Sw* ni *JTAG (5 pins)*. Esas opciones toman
**PB3 (SWO/JTDO)** y **PB4 (NJTRST)**, que en tu placa son TRIG y ECHO del HC-SR04.
Tampoco actives *SWV/SWO* en la configuración de depuración del ST-Link, porque eso
también le quita PB3 a TRIG.

## 2. System Core → RCC

| Campo | Valor |
|---|---|
| High Speed Clock (HSE) | **Disable** |
| Low Speed Clock (LSE) | **Disable** (el RTC se maneja por registros, fuera del .ioc) |
| Parameter Settings → Power Regulator Voltage Scale | **Power Regulator Voltage Scale 2** |
| Parameter Settings → Flash Latency | debe mostrar **2 WS (3 CPU cycle)**, no se toca |

**Trampas:**
- Si alguna vez pusiste HSE en *Crystal/Ceramic Resonator*, PH0/PH1 quedan como
  `RCC_OSC_IN/OUT`. Al pasar a *Disable* deben volver a gris. Comprueba en la vista del
  chip que no aparezcan en verde. Que `MX_GPIO_Init()` siga habilitando el reloj de
  GPIOH es normal y no molesta.
- **No** pongas LSE en *Crystal*. Si lo haces, CubeMX toma PC14/PC15 y genera
  `HAL_RCC_OscConfig` con LSE, que llama a `Error_Handler()` si el cristal no
  arranca. En Proteus nunca arranca, así que el programa se quedaría colgado.

## 3. Clock Configuration (pestaña)

Pon los valores **a mano, caja por caja**. No escribas 84 en HCLK ni pulses Enter: el
solucionador automático puede elegir otros M/N/P o cambiar la fuente al HSE.

1. **PLL Source Mux** → **HSI** (16 MHz).
2. **/M** = **16** → la entrada del VCO queda en 1 MHz.
3. **×N** = **336** → el VCO queda en 336 MHz.
4. **/P** = **/4** → PLLCLK = 84 MHz.
5. **/Q** = **7** → 48 MHz. No se usa, pero así no sale en rojo.
6. **System Clock Mux** → **PLLCLK**.
7. **AHB Prescaler** = **/1** → HCLK = **84 MHz**.
8. **APB1 Prescaler** = **/2** → PCLK1 = 42 MHz y **APB1 Timer clocks = 84 MHz**.
9. **APB2 Prescaler** = **/1** → PCLK2 = 84 MHz y **APB2 Timer clocks = 84 MHz**.

No debe quedar ninguna caja en rojo. TIM3 y TIM5 cuelgan de APB1 y TIM1 de APB2: los
tres reciben 84 MHz.

## 4. GPIO (clic en cada pin en la vista del chip → `GPIO_Output` o `GPIO_EXTIx`)

Después de elegir el modo, entra en **System Core → GPIO** y rellena la tabla.
Pon el **User Label** exactamente como aparece aquí, porque el código usa `FC51_Pin`,
`ECHO_Pin`, `TRIG_Pin`, etc.

| Pin | Modo en el chip | GPIO mode | Pull | Speed | Nivel inicial | User Label |
|---|---|---|---|---|---|---|
| PA4 | GPIO_Output | Output Push Pull | No pull | Low | Low | `M2_IN1` |
| PA5 | GPIO_Output | Output Push Pull | No pull | Low | Low | `M2_IN2` |
| PA6 | GPIO_Output | Output Push Pull | No pull | Low | Low | `M2_IN3` |
| PA7 | GPIO_Output | Output Push Pull | No pull | Low | Low | `M2_IN4` |
| PB0 | GPIO_Output | Output Push Pull | No pull | Low | Low | `M3_IN1` |
| PB1 | GPIO_Output | Output Push Pull | No pull | Low | Low | `M3_IN2` |
| PB2 | GPIO_Output | Output Push Pull | No pull | Low | Low | `M3_IN3` |
| PB10 | GPIO_Output | Output Push Pull | No pull | Low | Low | `M3_IN4` |
| PB3 | GPIO_Output | Output Push Pull | No pull | Low | Low | `TRIG` |
| PB12 | GPIO_Output | **Output Open Drain** | No pull | Low | **High** | `I2C_SCL` |
| PB13 | GPIO_Output | **Output Open Drain** | No pull | Low | **High** | `I2C_SDA` |
| PB4 | **GPIO_EXTI4** | External Interrupt, **Rising/Falling** edge | No pull | — | — | `ECHO` |
| PB14 | **GPIO_EXTI14** | External Interrupt, **Falling** edge | **Pull-up** | — | — | `FC51` |

**Trampas del I2C:**
- PB12/PB13 son **GPIO open-drain**, **no** el periférico I2C. En este chip ningún I2C
  por hardware sale por PB12/PB13. Si activas *Connectivity → I2C2*, CubeMX toma
  **PB10** (SCL, que es M3_IN4) y **PB3** (SDA, que es TRIG). Si activas *I2C3*, toma
  **PB4** (ECHO) y PA8. Deja todos los I2C en *Disable*.
- El nivel inicial debe ser **High**. En open-drain, "High" significa línea suelta: la
  sube la resistencia externa y el bus arranca en reposo. Si queda en Low, el PCF8574
  ve una condición de START falsa al arrancar.

> **Observación sobre el FC-51 (sin cambiar el esquemático):** el módulo FC-51 ya trae
> su propia resistencia de pull-up de 10 kΩ a 5 V en la salida del LM393. El manual del
> STM32 indica que en un pin FT con más de 3,6 V aplicados el pull interno debe estar
> desactivado. Funciona con *Pull-up*, que es lo que pide tu .ioc, pero lo estricto sería
> *No pull*. Lo dejo como lo describiste; si lo cambias, el firmware no se entera.

## 5. Timers → TIM1 (base de microsegundos)

*Mode:* **Clock Source = Internal Clock**. Los canales 1 a 4 en **Disable**.

| Parameter Settings | Valor |
|---|---|
| Prescaler | **83** |
| Counter Mode | Up |
| Counter Period | **65535** |
| Internal Clock Division | No Division |
| Repetition Counter | 0 |
| auto-reload preload | **Disable** |
| Trigger Output (TRGO) | Reset |

*NVIC Settings:* **todo sin marcar**. TIM1 solo se lee por `TIM1->CNT` y no genera
interrupciones. El firmware tiene que llamar a `HAL_TIM_Base_Start(&htim1)`: CubeMX lo
inicializa, pero no lo arranca.

## 6. Timers → TIM3 (tick de los motores, 0,5 ms)

*Mode:* **Clock Source = Internal Clock**.

| Parameter Settings | Valor |
|---|---|
| Prescaler | **83** |
| Counter Mode | Up |
| Counter Period | **499** |
| Internal Clock Division | No Division |
| auto-reload preload | **Enable** |

*NVIC Settings:* **TIM3 global interrupt ✔**.
Comprobación: 84 MHz / 84 / 500 = 2000 Hz → 0,5 ms.

## 7. Timers → TIM5 (PWM opcional del motor 1, 20 kHz)

*Mode:* **Channel1 a Channel4 = PWM Generation CH1 a CH4**. Clock Source se queda como
está (en tu .ioc no está puesto y el timer usa igualmente el reloj interno).
CubeMX los asigna así; verifica en el chip que queden en PA0 a PA3:

| Canal | Pin | User Label |
|---|---|---|
| TIM5_CH1 | PA0 | `M1_IN4` |
| TIM5_CH2 | PA1 | `M1_IN3` |
| TIM5_CH3 | PA2 | `M1_IN2` |
| TIM5_CH4 | PA3 | `M1_IN1` |

| Parameter Settings | Valor |
|---|---|
| Prescaler | **0** |
| Counter Mode | Up |
| Counter Period | **4199** |
| auto-reload preload | **Enable** |
| PWM Generation Channel 1 a 4 → Mode | PWM mode 1 |
| → Pulse | **0** |
| → Output compare preload | Enable |
| → Fast Mode | Disable |
| → CH Polarity | **High** |

*NVIC:* nada. El firmware del motor 1 vuelve a configurar PA0-PA3 como GPIO al
arrancar (lo verás en la prueba 8).

## 8. Connectivity → USART1 (HC-06)

*Mode:* **Asynchronous**, Hardware Flow Control = **Disable**.

**Trampa:** comprueba en el chip que TX y RX queden en **PA9/PA10**. USART1 también
puede salir por PB6/PB7 o por PA15/**PB3**. Si CubeMX elige PB3 como RX, te roba TRIG.
Si pasa, haz clic en PA10 y elige `USART1_RX`.

| Parameter Settings | Valor |
|---|---|
| Baud Rate | **9600** |
| Word Length | 8 Bits (including Parity) |
| Parity | None |
| Stop Bits | 1 |
| Data Direction | Receive and Transmit |
| Over Sampling | 16 Samples |

| GPIO Settings | Pull | Max output speed | User Label |
|---|---|---|---|
| PA9 (USART1_TX) | No pull | **Very High** | `BT_TX` |
| PA10 (USART1_RX) | **Pull-up** | **Very High** | `BT_RX` |

**DMA Settings → Add:**

| Campo | Valor |
|---|---|
| DMA Request | USART1_RX |
| Stream | **DMA2 Stream 2** (no el 5) |
| Direction | Peripheral To Memory |
| Priority | **Low** |
| Mode | **Normal** (no Circular) |
| Increment Address | Peripheral ☐, Memory **✔** |
| Data Width | Byte / Byte |
| Use Fifo | ☐ |

**NVIC Settings:** **USART1 global interrupt ✔**. Es obligatorio: la detección de IDLE
de `HAL_UARTEx_ReceiveToIdle_DMA` llega por esta interrupción. La de DMA2 Stream2 la
marca CubeMX sola.

## 9. System Core → NVIC

*Priority Group:* **4 bits for pre-emption priority, 0 bits for subpriority**.

| Interrupción | Enabled | Preemption |
|---|---|---|
| Time base: System tick timer (SysTick) | ✔ (fija) | **0** |
| EXTI line4 interrupt (ECHO) | **✔** | **1** |
| EXTI line[15:10] interrupts (FC-51) | **✔** | **2** |
| TIM3 global interrupt | ✔ | **3** |
| USART1 global interrupt | ✔ | **4** |
| DMA2 stream2 global interrupt | ✔ | **4** |

**Trampa:** CubeMX pone SysTick a **15** por defecto. Tu `Prueba_componentes.ioc` actual
está así. Con 15, cualquier `HAL_GetTick()` o `HAL_Delay()` dentro de una interrupción
se congela. Ponlo en **0**.

En la pestaña *Code generation* de NVIC deja **Generate IRQ handler ✔** y
**Call HAL handler ✔** en las cinco interrupciones de arriba.

## 10. Project Manager

**Project:**
- Project Name / Location: la carpeta del proyecto.
- **Toolchain / IDE = CMake** (compilador GCC).
- Firmware package: STM32Cube FW_F4 V1.28.3.
- Linker Settings: Minimum Heap Size **0x0**, Minimum Stack Size **0x400** (igual que SmartDose).

**Code Generator:**
- STM32Cube MCU packages: *Copy only the necessary library files*.
- *Generate peripheral initialization as a pair of '.c/.h' files*: **☐**. Todo queda en `main.c`.
- *Keep User Code when re-generating*: **✔**.
- *Delete previously generated files when not re-generated*: **☐**. Así no te borra
  nada fuera de lo que genera.
- *Backup previously generated files*: opcional.

**Advanced Settings:**
- Todos los periféricos con driver **HAL**.
- Orden de llamadas: `MX_GPIO_Init`, **`MX_DMA_Init` antes de** `MX_USART1_UART_Init`,
  y luego TIM1, TIM3, TIM5, USART1. Si `MX_DMA_Init` queda después de la UART, el DMA no
  se enlaza y `ReceiveToIdle_DMA` no recibe nada.
- *Do Not Generate Function Call*: todo **☐**.

**Carpeta `Core/Librerias`:** CubeMX no la gestiona. Tu `CMakeLists.txt` raíz ya la
busca y compila sola: ese archivo solo se genera una vez y CubeMX no lo pisa. Para
estas pruebas no hace falta.

**Linker:** `STM32F401XX_FLASH.ld` ya trae **RAM 64K / FLASH 256K**, que es lo que tiene
el F401CC. No hay que tocarlo. Después de cada *Generate Code*, revisa que sigan esos
valores.

**IWDG:** no está en el .ioc. Se configura por registros, y lo verás en la prueba 10.

## 11. Comprobación final antes de generar

- [ ] Vista del chip: PA0-PA7, PA9, PA10, PA13, PA14, PB0-PB4, PB10, PB12-PB14 en verde, y **nada más**.
- [ ] PH0/PH1, PC14/PC15 y PA8 libres (en gris).
- [ ] Clock Configuration sin rojo y HCLK = 84 MHz.
- [ ] NVIC: 0 / 1 / 2 / 3 / 4 / 4.
- [ ] Al generar, `main()` llama a `MX_GPIO_Init, MX_DMA_Init, MX_TIM1_Init, MX_TIM3_Init, MX_TIM5_Init, MX_USART1_UART_Init` en ese orden.
- [ ] En `SystemClock_Config()` aparecen `PLLN = 336`, `RCC_PLLP_DIV4`, `PLLQ = 7`, `VOLTAGE_SCALE2` y `FLASH_LATENCY_2`.
