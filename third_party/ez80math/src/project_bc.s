/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: MIT */
.section .text,"ax",@progbits
.assume ADL = 1
.globl _ezm_project_asm_b
.globl _ezm_project_asm_c
.type _ezm_project_asm_b,@function
.type _ezm_project_asm_c,@function
_ezm_project_asm_b:
    ld iy, 0
    add iy, sp
    ld bc, (iy + 6)
    ld de, (iy + 2)
    ld e, 0
    ld hl, 0
    ld a, 20
    jp .Lprefix4
.size _ezm_project_asm_b, .-_ezm_project_asm_b
_ezm_project_asm_c:
    ld iy, 0
    add iy, sp
    ld bc, (iy + 6)
    ld hl, (iy + 2)
    ld l, 0
    or a, a
    sbc hl, bc
    jp c, .Lzero
    ld a, (iy + 8)
    or a, a
    jr nz, .Lwide
    ld a, (iy + 7)
    or a, a
    jr z, .Lsmall
    ld hl, 0
    ld l, (iy + 4)
    ld de, (iy + 1)
    ld d, 0
    ld e, 0
    cp 16
    ld a, 16
    jr c, .Ldivide
    ld a, 12
    jp .Lprefix4
.Lwide:
    ld hl, 0
    ld l, (iy + 3)
    ld h, (iy + 4)
    ld de, 0
    cp 16
    ld a, 8
    jr c, .Ldivide
    ld a, 4
    jp .Lprefix4
.Lsmall:
    ld de, (iy + 2)
    ld e, 0
    ld hl, 0
    ld a, 20
.Lprefix4:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
.Ldivide:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Lrestore
    inc de
    jr .Lnext
.Lrestore:
    add hl, bc
.Lnext:
    dec a
    jr nz, .Ldivide
    ex de, hl
    ld e, 0
    ret
.Lzero:
    ld hl, 0
    ld e, 0
    ret
.size _ezm_project_asm_c, .-_ezm_project_asm_c
