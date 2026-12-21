/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: MIT */
.section .text,"ax",@progbits
.assume ADL = 1
.globl _ezm_project_asm_d
.type _ezm_project_asm_d,@function
_ezm_project_asm_d:
    ld iy, 0
    add iy, sp
    ld bc, (iy + 6)
    ld a, (iy + 8)
    or a, a
    jr nz, .Ld_wide
    ld a, (iy + 7)
    or a, a
    jr nz, .Ld_mid
    ld de, (iy + 2)
    ld e, 0
    ld hl, 0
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
    jp .Ld_20
.Ld_mid:
    ld hl, 0
    ld l, (iy + 4)
    ld de, (iy + 1)
    ld d, 0
    ld e, 0
    cp 16
    jp c, .Ld_16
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
    jp .Ld_12
.Ld_wide:
    ld hl, (iy + 2)
    ld l, 0
    or a, a
    sbc hl, bc
    jp c, .Ld_zero
    ld hl, 0
    ld l, (iy + 3)
    ld h, (iy + 4)
    ld de, 0
    cp 16
    jp c, .Ld_8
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
    jp .Ld_4
.Ld_20:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Ld_restore_20
    inc de
    jr .Ld_next_20
.Ld_restore_20:
    add hl, bc
.Ld_next_20:
.Ld_19:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Ld_restore_19
    inc de
    jr .Ld_next_19
.Ld_restore_19:
    add hl, bc
.Ld_next_19:
.Ld_18:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Ld_restore_18
    inc de
    jr .Ld_next_18
.Ld_restore_18:
    add hl, bc
.Ld_next_18:
.Ld_17:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Ld_restore_17
    inc de
    jr .Ld_next_17
.Ld_restore_17:
    add hl, bc
.Ld_next_17:
.Ld_16:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Ld_restore_16
    inc de
    jr .Ld_next_16
.Ld_restore_16:
    add hl, bc
.Ld_next_16:
.Ld_15:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Ld_restore_15
    inc de
    jr .Ld_next_15
.Ld_restore_15:
    add hl, bc
.Ld_next_15:
.Ld_14:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Ld_restore_14
    inc de
    jr .Ld_next_14
.Ld_restore_14:
    add hl, bc
.Ld_next_14:
.Ld_13:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Ld_restore_13
    inc de
    jr .Ld_next_13
.Ld_restore_13:
    add hl, bc
.Ld_next_13:
.Ld_12:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Ld_restore_12
    inc de
    jr .Ld_next_12
.Ld_restore_12:
    add hl, bc
.Ld_next_12:
.Ld_11:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Ld_restore_11
    inc de
    jr .Ld_next_11
.Ld_restore_11:
    add hl, bc
.Ld_next_11:
.Ld_10:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Ld_restore_10
    inc de
    jr .Ld_next_10
.Ld_restore_10:
    add hl, bc
.Ld_next_10:
.Ld_9:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Ld_restore_9
    inc de
    jr .Ld_next_9
.Ld_restore_9:
    add hl, bc
.Ld_next_9:
.Ld_8:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Ld_restore_8
    inc de
    jr .Ld_next_8
.Ld_restore_8:
    add hl, bc
.Ld_next_8:
.Ld_7:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Ld_restore_7
    inc de
    jr .Ld_next_7
.Ld_restore_7:
    add hl, bc
.Ld_next_7:
.Ld_6:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Ld_restore_6
    inc de
    jr .Ld_next_6
.Ld_restore_6:
    add hl, bc
.Ld_next_6:
.Ld_5:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Ld_restore_5
    inc de
    jr .Ld_next_5
.Ld_restore_5:
    add hl, bc
.Ld_next_5:
.Ld_4:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Ld_restore_4
    inc de
    jr .Ld_next_4
.Ld_restore_4:
    add hl, bc
.Ld_next_4:
.Ld_3:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Ld_restore_3
    inc de
    jr .Ld_next_3
.Ld_restore_3:
    add hl, bc
.Ld_next_3:
.Ld_2:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Ld_restore_2
    inc de
    jr .Ld_next_2
.Ld_restore_2:
    add hl, bc
.Ld_next_2:
.Ld_1:
    ex de, hl
    add hl, hl
    ex de, hl
    adc hl, hl
    sbc hl, bc
    jr c, .Ld_restore_1
    inc de
    jr .Ld_next_1
.Ld_restore_1:
    add hl, bc
.Ld_next_1:
    ex de, hl
    ld e, 0
    ret
.Ld_zero:
    ld hl, 0
    ld e, 0
    ret
.size _ezm_project_asm_d, .-_ezm_project_asm_d
