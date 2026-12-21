/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Adapted from AGONOIDS f522c674. */
#ifndef HIGHSCORE_H
#define HIGHSCORE_H
#include <stdint.h>
#define HS_COUNT 10
typedef struct { char name[4]; uint32_t score; } Highscore;
extern Highscore highscores[HS_COUNT];
extern const char initials_charset[];
extern const unsigned initials_charset_count;
void hs_load(void);
int hs_rank(uint32_t score);
int hs_insert(const char *name,uint32_t score);
#ifndef AGONZONE_RELEASE_BUILD
int hs_test(void);
#endif
#endif
