/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: MIT */
#ifndef EZ80MATH_H
#define EZ80MATH_H
#include <stdint.h>
/* z: 16..0xffffff; magnitude: 0..65535. */
/* Native ADL int ABI; -1023 <= v <= 1023, 128 <= z <= 0xffffff. */
int ezm_project_signed12(int v, unsigned int z);
uint32_t ezm_project(uint16_t magnitude, uint32_t z);
int32_t ezm_q14(int32_t x);
int32_t ezm_mul16(int16_t a, int16_t b);
uint32_t ref_project(uint16_t magnitude, uint32_t z);
int32_t ref_q14(int32_t x);
int32_t ref_mul16(int16_t a, int16_t b);
uint32_t ezm_project_c(uint16_t magnitude, uint32_t z);
int32_t ezm_q14_c(int32_t x);
int32_t ezm_mul16_c(int16_t a, int16_t b);
uint32_t ezm_project_asm_a(uint16_t magnitude, uint32_t z);
uint32_t ezm_project_asm_b(uint16_t magnitude, uint32_t z);
uint32_t ezm_project_asm_c(uint16_t magnitude, uint32_t z);
uint32_t ezm_project_asm_d(uint16_t magnitude, uint32_t z);
int32_t ezm_q14_asm_a(int32_t x);
int32_t ezm_q14_asm_b(int32_t x);
int32_t ezm_mul16_asm_a(int16_t a, int16_t b);
int32_t ezm_mul16_asm_b(int16_t a, int16_t b);
int32_t ezm_mul16_asm_c(int16_t a, int16_t b);
/* Exact mathematical products/sum, then truncation toward zero. */
int32_t ezm_mul_q14(int16_t a,int16_t b);
int32_t ref_mul_q14(int16_t a,int16_t b);
int32_t base_mul_q14(int16_t a,int16_t b);
int32_t asm_mul_q14(int16_t a,int16_t b);
int32_t ezm_madd_q14(int16_t a,int16_t b,int16_t c,int16_t d);
int32_t ref_madd_q14(int16_t a,int16_t b,int16_t c,int16_t d);
int32_t base_madd_q14(int16_t a,int16_t b,int16_t c,int16_t d);
int32_t asm_madd_q14(int16_t a,int16_t b,int16_t c,int16_t d);
int32_t ezm_msub_q14(int16_t a,int16_t b,int16_t c,int16_t d);
int32_t ref_msub_q14(int16_t a,int16_t b,int16_t c,int16_t d);
int32_t base_msub_q14(int16_t a,int16_t b,int16_t c,int16_t d);
int32_t asm_msub_q14(int16_t a,int16_t b,int16_t c,int16_t d);
int signed12_tests(int tests,int benches);
int fused_tests(int tests,int benches);
#endif
