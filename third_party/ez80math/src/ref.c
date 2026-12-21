/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: MIT */
#include "ez80math.h"
uint32_t ref_project(uint16_t m, uint32_t z) { return ((uint32_t)m * 256UL) / z; }
int32_t ref_q14(int32_t x) { return x / 16384L; }
int32_t ref_mul16(int16_t a, int16_t b) { return (int32_t)a * (int32_t)b; }
