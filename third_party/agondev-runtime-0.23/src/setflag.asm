; ===========================================================================
; setflag.s -- eZ80 (ADL mode) compiler runtime helper __setflag
;
; Independent implementation, iteration 2 (regression revision 003).
;
; Purpose
;   Normalise the Sign flag after a signed arithmetic comparison:
;
;       S_out = S_in XOR P/V_in
;
;   All other flag bits, the accumulator, every general purpose register and
;   the stack pointer are preserved.  No writable static/global memory is used,
;   no external symbols are referenced.
;
; Structure
;   If P/V is clear the S flag is already correct, so the helper returns
;   immediately: 1 byte, no stack, no register access.
;   If P/V is set the mask is the constant 0x80, so the flag byte only has to
;   be XORed with 0x80 and written back.
;
; Mode
;   eZ80, ADL mode.  Stack operand widths are mode-dependent; this routine is specified for ADL.
;
; Licence
;   SPDX-License-Identifier: MIT
;   Copyright (c) 2026 Tobias Erichsen -- see LICENSES/MIT.txt
; ===========================================================================

	.assume	adl=1
	.section .text.__setflag,"ax",@progbits
	.globl	__setflag
	.type	__setflag, @function

; ---------------------------------------------------------------------------
; Flag layout of F (bit 7 ... bit 0):
;   7 S, 6 Z, 5 -, 4 H, 3 -, 2 P/V, 1 N, 0 C
; ---------------------------------------------------------------------------
__setflag:
	ret	po			; E0          P/V = 0 -> S is already correct

; --- P/V = 1: F_out = F_in XOR 0x80 ---------------------------------------
	push	bc			; C5          save caller BC (3 bytes in ADL)
	push	af			; F5          [SP]=F_in, [SP+1]=A_in (2 bytes)
	pop	bc			; C1          BC = F_in, A_in, saved_BC_low ; SP += 3

	ld	a, c			; 79          A = F_in
	xor	0x80			; EE 80       A = F_in XOR 0x80 = F_out
	ld	c, a			; 4F          C = F_out (B and BC bits 23:16 unchanged)

	push	bc			; C5          [SP]=F_out, [SP+1]=A_in, [SP+2]=saved_BC_low
	pop	af			; F1          A = A_in, F = F_out
	pop	bc			; C1          restore caller BC
	ret				; C9
	.size	__setflag, .-__setflag
