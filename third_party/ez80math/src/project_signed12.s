/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: MIT */
.section .text,"ax",@progbits
.assume ADL = 1
/* Restricted ABI: native signed int (24 bits), unsigned int depth.
 * |v| <= 1023, 128 <= z <= 0xffffff. No range checks here. */
.globl _ezm_project_signed12
_ezm_project_signed12:
    ld iy,0
    add iy,sp
    ld bc,(iy+6)
    ld hl,(iy+3)
    bit 7,(iy+5)
    jp .Lsigned
.Lsigned:
    jr z,.Lpositive
    ex de,hl
    ld hl,0
    or a,a
    sbc hl,de
    call .Ldivide
    ex de,hl
    ld hl,0
    or a,a
    sbc hl,de
    ret
.Lpositive:
    ; tail call, BC and IY preserved by core
.Ldivide:
    ld a,h
    ld h,l
    ld l,0
    add hl,hl
    add hl,hl
    add hl,hl
    add hl,hl
    add hl,hl
    add hl,hl
    add hl,hl
    add hl,hl
    ex de,hl
    ld hl,0
    ld l,a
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
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Lsdrestore12
    inc de
    jr .Lsdnext12
.Lsdrestore12:
    add hl, bc
.Lsdnext12:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Lsdrestore11
    inc de
    jr .Lsdnext11
.Lsdrestore11:
    add hl, bc
.Lsdnext11:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Lsdrestore10
    inc de
    jr .Lsdnext10
.Lsdrestore10:
    add hl, bc
.Lsdnext10:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Lsdrestore9
    inc de
    jr .Lsdnext9
.Lsdrestore9:
    add hl, bc
.Lsdnext9:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Lsdrestore8
    inc de
    jr .Lsdnext8
.Lsdrestore8:
    add hl, bc
.Lsdnext8:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Lsdrestore7
    inc de
    jr .Lsdnext7
.Lsdrestore7:
    add hl, bc
.Lsdnext7:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Lsdrestore6
    inc de
    jr .Lsdnext6
.Lsdrestore6:
    add hl, bc
.Lsdnext6:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Lsdrestore5
    inc de
    jr .Lsdnext5
.Lsdrestore5:
    add hl, bc
.Lsdnext5:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Lsdrestore4
    inc de
    jr .Lsdnext4
.Lsdrestore4:
    add hl, bc
.Lsdnext4:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Lsdrestore3
    inc de
    jr .Lsdnext3
.Lsdrestore3:
    add hl, bc
.Lsdnext3:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Lsdrestore2
    inc de
    jr .Lsdnext2
.Lsdrestore2:
    add hl, bc
.Lsdnext2:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Lsdrestore1
    inc de
    jr .Lsdnext1
.Lsdrestore1:
    add hl, bc
.Lsdnext1:
    ex de, hl
    ret
