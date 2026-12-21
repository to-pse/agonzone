/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: MIT */
.section .text,"ax",@progbits
.assume ADL = 1
.globl _ezm_q14_asm_a
.type _ezm_q14_asm_a,@function
_ezm_q14_asm_a:
    ld iy,0
    add iy,sp
    ld a,(iy+6)
    ld h,a
    ld l,(iy+5)
    ld c,(iy+4)
    bit 7,a
    jr z,.qa_extract
    ld a,(iy+3)
    add a,255
    ld a,c
    adc a,63
    ld c,a
    ld a,l
    adc a,0
    ld l,a
    ld a,h
    adc a,0
    ld h,a
.qa_extract:
    ld a,h
    ld de,0
    bit 7,a
    jr z,.qa_pack
    dec de
.qa_pack:
    ex de,hl
    ld h,d
    ld l,e
    add hl,hl
    add hl,hl
    ld a,c
    rlca
    rlca
    and a,3
    or a,l
    ld l,a
    ld e,0
    bit 7,d
    ret z
    dec e
    ret
.size _ezm_q14_asm_a,.-_ezm_q14_asm_a

.globl _ezm_q14_asm_b
.type _ezm_q14_asm_b,@function
_ezm_q14_asm_b:
    ld iy,0
    add iy,sp
    ld a,(iy+6)
    ld hl,0
    ld e,0
    bit 7,a
    jr z,.qb_pack
    dec hl
    dec e
.qb_pack:
    ld h,a
    ld l,(iy+5)
    add hl,hl
    add hl,hl
    ld a,(iy+4)
    rlca
    rlca
    and a,3
    or a,l
    ld l,a
    bit 7,e
    ret z
    ld a,(iy+4)
    and a,63
    or a,(iy+3)
    ret z
    inc hl
    ld bc,0
    or a,a
    sbc hl,bc
    ret nz
    ld e,0
    ret
.size _ezm_q14_asm_b,.-_ezm_q14_asm_b
