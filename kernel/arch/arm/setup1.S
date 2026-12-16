/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * ARMv7/AAPCS32 setup-stage primitives.
 *
 * These are the first routines from base/setup1.S expressed for AArch32.
 * memcpy8 copies bytes forward. rmemcpy32 copies bytes backward and preserves
 * every byte for arbitrary lengths, including non-word-aligned tails.
 * Higher-level setup/start relocation is
 * deliberately not exported until its 64-bit physical-address handling and
 * entry-state contract have been ported and tested.
 */
.syntax unified
.arm
.text
.align 2

.global memcpy8
.type memcpy8, %function
memcpy8:
    cmp     r2, #0
    ble     2f
1:
    ldrb    r3, [r1], #1
    strb    r3, [r0], #1
    subs    r2, r2, #1
    bne     1b
2:
    bx      lr
.size memcpy8, .-memcpy8

.global rmemcpy32
.type rmemcpy32, %function
rmemcpy32:
    cmp     r2, #0
    ble     4f
    add     r0, r0, r2
    add     r1, r1, r2
3:
    ldrb    r3, [r1, #-1]!
    strb    r3, [r0, #-1]!
    subs    r2, r2, #1
    bne     3b
4:
    bx      lr
.size rmemcpy32, .-rmemcpy32

.section .note.GNU-stack,"",%progbits
