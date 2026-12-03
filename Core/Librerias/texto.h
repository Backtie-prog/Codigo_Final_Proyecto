/* .------------------------------------------------------------------------.
 * | @file   texto.h                                                [ A a ] |
 * |                                                                        |
 * | @brief  Utilidades de texto sin printf ni malloc.                      |
 * |         Formatos de txt_formato: %s %c %u %02u (y %% para '%').        |
 * '------------------------------------------------------------------------' */
#ifndef TEXTO_H
#define TEXTO_H

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Quita espacios y tabuladores a ambos lados (modifica s). NULL -> NULL. */
char *txt_recortar(char *s);

/* Corta s en el primer 'sep' y devuelve lo que sigue, o NULL si no hay. */
char *txt_separar(char *s, char sep);

/* Entero decimal (recortado, solo digitos, <= 6 cifras) dentro de [min, max]. */
bool txt_numero(char *s, uint32_t min, uint32_t max, uint32_t *valor);

/* true si s solo tiene ASCII visible (la LCD no tiene tildes ni enie). */
bool txt_imprimible(const char *s);

/* Formatea en dst (siempre termina en '\0', recorta si no cabe).
 * %u espera un entero de 32 bits (uint8_t/uint16_t tambien sirven). */
void txt_formato(char *dst, size_t tam, const char *fmt, ...);
void txt_vformato(char *dst, size_t tam, const char *fmt, va_list ap);

#endif /* TEXTO_H */
