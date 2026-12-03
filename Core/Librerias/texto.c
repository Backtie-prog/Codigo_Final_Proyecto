/* .------------------------------------------------------------------------.
 * | @file   texto.c                                                [ A a ] |
 * |                                                                        |
 * | @brief  Utilidades de texto sin printf ni malloc: recortar, separar,   |
 * |         leer numeros con rango y un formateador minimo que reemplaza a |
 * |         sprintf (~2 KB de Flash menos).                                |
 * '------------------------------------------------------------------------' */
#include "texto.h"
#include <string.h>

/* ~~ Analisis de comandos ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */
char *txt_recortar(char *s)
{
  if (s == NULL) return NULL;
  while (*s == ' ' || *s == '\t') s++;
  char *fin = s + strlen(s);
  while (fin > s && (fin[-1] == ' ' || fin[-1] == '\t')) *--fin = '\0';
  return s;
}

char *txt_separar(char *s, char sep)
{
  char *corte = (s != NULL) ? strchr(s, sep) : NULL;
  if (corte != NULL) *corte++ = '\0';
  return corte;
}

bool txt_numero(char *s, uint32_t min, uint32_t max, uint32_t *valor)
{
  s = txt_recortar(s);
  if (s == NULL || *s == '\0' || strlen(s) > 6U) return false;

  uint32_t v = 0;
  for (; *s != '\0'; s++)
  {
    if (*s < '0' || *s > '9') return false;
    v = v * 10U + (uint32_t)(*s - '0');
  }
  *valor = v;
  return v >= min && v <= max;
}

bool txt_imprimible(const char *s)
{
  for (; *s != '\0'; s++)
  {
    if (*s < 0x20 || *s > 0x7E) return false;
  }
  return true;
}

/* ~~ Formateador minimo (%s %c %u %02u) ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ */
typedef struct
{
  char  *dst;
  size_t tam;
  size_t n;
} salida_t;

static void poner(salida_t *o, char c)
{
  if (o->n + 1U < o->tam) o->dst[o->n++] = c;
}

void txt_vformato(char *dst, size_t tam, const char *fmt, va_list ap)
{
  salida_t o = { dst, tam, 0 };

  for (; *fmt != '\0'; fmt++)
  {
    if (*fmt != '%')
    {
      poner(&o, *fmt);
      continue;
    }

    uint8_t ancho = 0;                       /* "%02u" -> ancho 2 con ceros */
    if (fmt[1] == '0' && fmt[2] != '\0')
    {
      ancho = (uint8_t)(fmt[2] - '0');
      fmt += 2;
    }

    switch (*++fmt)
    {
      case 's':
        for (const char *s = va_arg(ap, const char *); *s != '\0'; s++) poner(&o, *s);
        break;

      case 'c':
        poner(&o, (char)va_arg(ap, int));
        break;

      case 'u':
      {
        char cifras[10];
        uint8_t k = 0;
        for (uint32_t v = va_arg(ap, uint32_t); v != 0U || k == 0U || k < ancho; v /= 10U)
        {
          cifras[k++] = (char)('0' + v % 10U);
        }
        while (k > 0U) poner(&o, cifras[--k]);
        break;
      }

      case '\0':                             /* '%' suelto al final */
        fmt--;
        break;

      default:                               /* "%%" */
        poner(&o, *fmt);
        break;
    }
  }
  if (tam > 0U) dst[o.n] = '\0';
}

void txt_formato(char *dst, size_t tam, const char *fmt, ...)
{
  va_list ap;
  va_start(ap, fmt);
  txt_vformato(dst, tam, fmt, ap);
  va_end(ap);
}
