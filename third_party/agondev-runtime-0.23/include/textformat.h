/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: MIT
 */
#ifndef TEXTFORMAT_H
#define TEXTFORMAT_H
#include <stddef.h>
typedef struct { char *next; size_t remaining; int count; unsigned char console; } TextFormat;
void text_begin(TextFormat *t, char *buffer, size_t size);
void text_add(TextFormat *t, const char *s);
void text_uint(TextFormat *t, unsigned long value, unsigned width, char pad);
/* On target use <stdio.h>. Host tests reserve libc names for diagnostics. */
#ifndef AGONDEV
int rt_printf(const char *format, ...) __attribute__((format(__printf__,1,2)));
int rt_snprintf(char *buffer, size_t size, const char *format, ...)
    __attribute__((format(__printf__,3,4)));
#endif
#endif
