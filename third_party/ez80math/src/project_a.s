/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: MIT */
.section .text,"ax",@progbits
.assume ADL = 1
.globl _ezm_project_asm_a
.type _ezm_project_asm_a,@function
.extern __idivu
_ezm_project_asm_a:
    ld iy, 0
    add iy, sp
    ld hl, (iy + 2)
    ld l, 0
    ld bc, (iy + 6)
    call __idivu
    ld e, 0
    ret
.size _ezm_project_asm_a, .-_ezm_project_asm_a
