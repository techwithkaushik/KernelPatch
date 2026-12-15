/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Verify that setjmp/longjmp restore AAPCS32 callee-saved core registers. */
.syntax unified
.arm
.text
.align 2
.global arm32_test_setjmp_callee_saved
.type arm32_test_setjmp_callee_saved, %function
arm32_test_setjmp_callee_saved:
    /* Preserve this test function's caller state and keep SP 8-byte aligned. */
    push    {r4-r11, r12, lr}
    sub     sp, sp, #8

    mov     r4, #0x44
    mov     r5, #0x55
    mov     r6, #0x66
    mov     r7, #0x77
    mov     r8, #0x88
    mov     r9, #0x99
    mov     r10, #0xaa
    mov     r11, #0xbb

    ldr     r0, =arm32_test_jmp_buf
    bl      setjmp
    cmp     r0, #0
    bne     2f

    /* Destroy the saved register values before jumping back. */
    mov     r4, #1
    mov     r5, #2
    mov     r6, #3
    mov     r7, #4
    mov     r8, #5
    mov     r9, #6
    mov     r10, #7
    mov     r11, #8
    ldr     r0, =arm32_test_jmp_buf
    mov     r1, #9
    bl      longjmp

2:
    mov     r0, #0
    cmp     r4, #0x44
    moveq   r1, #0
    movne   r1, #1
    orr     r0, r0, r1
    cmp     r5, #0x55
    movne   r0, #1
    cmp     r6, #0x66
    movne   r0, #1
    cmp     r7, #0x77
    movne   r0, #1
    cmp     r8, #0x88
    movne   r0, #1
    cmp     r9, #0x99
    movne   r0, #1
    cmp     r10, #0xaa
    movne   r0, #1
    cmp     r11, #0xbb
    movne   r0, #1

    add     sp, sp, #8
    pop     {r4-r11, r12, pc}
.size arm32_test_setjmp_callee_saved, .-arm32_test_setjmp_callee_saved

.bss
.align 3
.type arm32_test_jmp_buf, %object
arm32_test_jmp_buf:
    .space 64
.size arm32_test_jmp_buf, .-arm32_test_jmp_buf
