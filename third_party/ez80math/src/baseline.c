/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: MIT */
#include "ez80math.h"
#include <limits.h>
uint32_t ezm_project_c(uint16_t magnitude, uint32_t z) {
#if UINT_MAX >= 0xffffffUL
    return ((unsigned int)magnitude << 8) / (unsigned int)z;
#else
    return ((uint32_t)magnitude << 8) / z;
#endif
}
int32_t ezm_q14_c(int32_t x) { return (x < 0 ? x + 16383L : x) >> 14; }
int32_t ezm_mul16_c(int16_t a, int16_t b) { return (int32_t)a * (int32_t)b; }
