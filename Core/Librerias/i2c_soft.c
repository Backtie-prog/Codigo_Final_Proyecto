/* .------------------------------------------------------------------------.
 * | @file   i2c_soft.c                                            ( o.o)~~ |
 * |                                                                        |
 * | @brief  I2C maestro por software, ~100 kHz. SCL = PB12, SDA = PB13.    |
 * |                                                                        |
 * | Los dos pines son salidas de drenador abierto: escribir 1 suelta la    |
 * | linea (la suben R1 4.7k y R2 5.1k del esquematico) y 0 la baja.        |
 * | Asi se puede leer el ACK en SDA y respetar si un esclavo estira SCL.   |
 * | Las pausas usan el contador libre de TIM1 (1 us por cuenta).           |
 * '------------------------------------------------------------------------' */
#include "i2c_soft.h"
#include "main.h"
#include <stdbool.h>

#define MEDIO_PERIODO_US  5U     /* 5 us en alto + 5 us en bajo = 100 kHz   */
#define ESTIRA_MAX_US     500U   /* sin pull-up en SCL se rinde y da error  */

I2C_HandleTypeDef hi2c_soft;
static uint8_t alias_de = 0, alias_a = 0;

/* ~~ Lineas del bus ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */
#define SCL_SOLTAR()  (I2C_SCL_GPIO_Port->BSRR = I2C_SCL_Pin)
#define SCL_BAJAR()   (I2C_SCL_GPIO_Port->BSRR = (uint32_t)I2C_SCL_Pin << 16U)
#define SDA_SOLTAR()  (I2C_SDA_GPIO_Port->BSRR = I2C_SDA_Pin)
#define SDA_BAJAR()   (I2C_SDA_GPIO_Port->BSRR = (uint32_t)I2C_SDA_Pin << 16U)
#define SCL_ALTA()    ((I2C_SCL_GPIO_Port->IDR & I2C_SCL_Pin) != 0U)
#define SDA_ALTA()    ((I2C_SDA_GPIO_Port->IDR & I2C_SDA_Pin) != 0U)
#define US_AHORA()    ((uint16_t)TIM1->CNT)

static void pausa(void)
{
  uint16_t t0 = US_AHORA();
  while ((uint16_t)(US_AHORA() - t0) < MEDIO_PERIODO_US) { }
}

/* Suelta SCL y espera a que suba (un esclavo puede retenerla). */
static bool scl_subir(void)
{
  SCL_SOLTAR();
  uint16_t t0 = US_AHORA();
  while (!SCL_ALTA())
  {
    if ((uint16_t)(US_AHORA() - t0) > ESTIRA_MAX_US) return false;
  }
  pausa();
  return true;
}

static bool condicion_inicio(void)
{
  SDA_SOLTAR();
  if (!scl_subir() || !SDA_ALTA()) return false;     /* bus ocupado o sin pull-up */
  SDA_BAJAR();
  pausa();
  SCL_BAJAR();
  pausa();
  return true;
}

static void condicion_fin(void)
{
  SDA_BAJAR();
  pausa();
  (void)scl_subir();
  SDA_SOLTAR();
  pausa();
}

/* Envia un byte (MSB primero) y devuelve true si el esclavo dio ACK. */
static bool escribir_byte(uint8_t dato)
{
  for (uint8_t mascara = 0x80U; mascara != 0U; mascara >>= 1)
  {
    if (dato & mascara) SDA_SOLTAR(); else SDA_BAJAR();
    pausa();
    if (!scl_subir()) return false;
    SCL_BAJAR();
  }
  SDA_SOLTAR();                             /* el esclavo responde en SDA */
  pausa();
  if (!scl_subir()) return false;
  bool ack = !SDA_ALTA();
  SCL_BAJAR();
  pausa();
  return ack;
}

/* ~~ API publica ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */
void i2c_soft_init(void)
{
  TIM1->CR1 |= TIM_CR1_CEN;                 /* reloj de las pausas (ya lo arranca hcsr04) */
  SDA_SOLTAR();
  SCL_SOLTAR();
  pausa();

  /* Si un esclavo quedo a medio byte (reset en plena transmision) retiene
   * SDA: hasta 9 pulsos de reloj lo terminan y luego se envia un STOP. */
  for (uint8_t i = 0; i < 9U && !SDA_ALTA(); i++)
  {
    SCL_BAJAR();
    pausa();
    (void)scl_subir();
  }
  condicion_fin();
}

bool i2c_soft_bus_libre(void)
{
  SCL_SOLTAR();
  SDA_SOLTAR();
  pausa();
  return SCL_ALTA() && SDA_ALTA();
}

bool i2c_soft_responde(uint8_t dir)
{
  bool ack = condicion_inicio() && escribir_byte((uint8_t)(dir & 0xFEU));
  condicion_fin();
  return ack;
}

void i2c_soft_alias(uint8_t de, uint8_t a)
{
  alias_de = (uint8_t)(de & 0xFEU);
  alias_a  = (uint8_t)(a & 0xFEU);
}

HAL_StatusTypeDef HAL_I2C_Master_Transmit(I2C_HandleTypeDef *hi2c, uint16_t DevAddress,
                                          uint8_t *pData, uint16_t Size, uint32_t Timeout)
{
  (void)hi2c;
  (void)Timeout;

  uint8_t dir = (uint8_t)(DevAddress & 0xFEU);
  if (dir == alias_de) dir = alias_a;
  bool ok = condicion_inicio() && escribir_byte(dir);
  for (uint16_t i = 0; ok && i < Size; i++) ok = escribir_byte(pData[i]);
  condicion_fin();
  return ok ? HAL_OK : HAL_ERROR;
}
