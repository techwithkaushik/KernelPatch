/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * AAPCS32 bootstrap copy primitives.
 *
 * These are deliberately standalone building blocks. They are not wired into
 * the production kpimg entry path until the ARM32 linker layout and setup ABI
 * have been implemented and validated.
 */

.syntax unified
.arm
.text
.align 2

.global arm32_memcpy8
.type arm32_memcpy8, %function
arm32_memcpy8:
    cmp     r2, #0
    beq     2f
1:
    ldrb    r3, [r1], #1
    strb    r3, [r0], #1
    subs    r2, r2, #1
    bne     1b
2:
    bx      lr
.size arm32_memcpy8, .-arm32_memcpy8

.global arm32_rmemcpy32
.type arm32_rmemcpy32, %function
arm32_rmemcpy32:
    /* Copy complete 32-bit words from the end toward the beginning. */
    cmp     r2, #4
    blo     4f
    bic     r2, r2, #3
3:
    subs    r2, r2, #4
    ldr     r3, [r1, r2]
    str     r3, [r0, r2]
    cmp     r2, #0
    bne     3b
4:
    bx      lr
.size arm32_rmemcpy32, .-arm32_rmemcpy32

.section .note.GNU-stack,"",%progbits
