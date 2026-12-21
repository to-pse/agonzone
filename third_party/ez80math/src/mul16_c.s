/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: MIT */
.section .text,"ax",@progbits
.assume ADL = 1
.globl _ezm_mul16_asm_c
.type _ezm_mul16_asm_c,@function
_ezm_mul16_asm_c:
 ld iy,0
 add iy,sp
 ; p00 in DE, cross products in HL and BC
 ld de,0
 ld d,(iy+3)
 ld e,(iy+6)
 mlt de
 ld hl,0
 ld h,(iy+3)
 ld l,(iy+7)
 mlt hl
 ld bc,0
 ld b,(iy+4)
 ld c,(iy+6)
 mlt bc
 add hl,bc
 ld bc,0
 ld c,d
 add hl,bc
 ; t = p01+p10+high(p00), save its three bytes
 push hl
 ; high word = p11 + (t >> 8)
 ld hl,0
 ld h,(iy+4)
 ld l,(iy+7)
 mlt hl
 ld bc,0
 ld c,(iy-2)
 ld b,(iy-1)
 add hl,bc
 ; signed correction modulo 65536; upper HL byte irrelevant
 bit 7,(iy+4)
 jr z,.mc_a
 ld bc,(iy+6)
 or a,a
 sbc hl,bc
.mc_a:
 bit 7,(iy+7)
 jr z,.mc_b
 ld bc,(iy+3)
 or a,a
 sbc hl,bc
.mc_b:
 ; stack currently [t0,t1,t2], turn into [p00low,t0,highwordlow]
 ld a,(iy-3)
 ld (iy-2),a
 ld (iy-3),e
 ld (iy-1),l
 ld e,h
 pop hl
 ret
.size _ezm_mul16_asm_c, .-_ezm_mul16_asm_c
