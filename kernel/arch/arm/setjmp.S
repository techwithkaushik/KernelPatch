/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * ARMv7-A AArch32 implementation of the minimal AAPCS32 jmp_buf used by the shared puff inflater.
 *
 * jmp_buf is unsigned long[16]. Save the callee-saved core registers, SP and
 * LR. The remaining words are reserved so the public buffer stays generously
 * sized and naturally aligned.
 */

.syntax unified
.arm
.text
.align 2

.global setjmp
.type setjmp, %function
setjmp:
    /* r0 points to jmp_buf. AAPCS32 callee-saved registers are r4-r11. */
    stmia   r0!, {r4-r11}
    str     sp, [r0, #0]
    str     lr, [r0, #4]
    mov     r0, #0
    bx      lr
.size setjmp, .-setjmp

.global longjmp
.type longjmp, %function
longjmp:
    /* r0 = jmp_buf, r1 = requested return value. */
    ldmia   r0!, {r4-r11}
    ldr     r2, [r0, #0]
    ldr     lr, [r0, #4]
    mov     sp, r2

    /* ISO C requires longjmp(env, 0) to make setjmp return 1. */
    cmp     r1, #0
    moveq   r1, #1
    mov     r0, r1
    bx      lr
.size longjmp, .-longjmp
