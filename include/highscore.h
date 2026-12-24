/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Adapted from AGONOIDS f522c674. */
#ifndef HIGHSCORE_H
#define HIGHSCORE_H
#include <agonvec/scores.h>
#define HS_COUNT 10
extern av_scores highscores;
static inline uint32_t hs_best(void) {
    return highscores.count?highscores.entries[0].score:0;
}
void hs_load(void);
int hs_insert(const char *name,uint32_t score);
#ifndef AGONZONE_RELEASE_BUILD
int hs_test(void);
#endif
#endif
