/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * ARMv7-A cache maintenance primitives.
 *
 * These routines are deliberately kept separate from the AArch64 cache.S
 * until the ARM32 bootstrap and page-table paths are integrated.
 * AAPCS32: r0=start/address, r1=length or end (exclusive).
 */
.syntax unified
.arm
.text
.align 2

.global kp_arm32_flush_icache_all
.type kp_arm32_flush_icache_all, %function
kp_arm32_flush_icache_all:
    mov     r0, #0
    mcr     p15, 0, r0, c7, c5, 0      /* ICIALLU */
    dsb     ish
    isb
    bx      lr
.size kp_arm32_flush_icache_all, .-kp_arm32_flush_icache_all

.global kp_arm32_clean_dcache_area
.type kp_arm32_clean_dcache_area, %function
kp_arm32_clean_dcache_area:
    cmp     r1, #0
    bxeq    lr
    add     r1, r0, r1                  /* exclusive end */
    mrc     p15, 0, r2, c0, c0, 1      /* CTR */
    ubfx    r2, r2, #16, #4            /* DminLine */
    mov     r3, #4
    lsl     r2, r3, r2                 /* line bytes */
    sub     r3, r2, #1
    bic     r0, r0, r3                 /* align start down */
1:
    cmp     r0, r1
    bhs     2f
    mcr     p15, 0, r0, c7, c10, 1     /* DCCMVAU: clean to PoU */
    add     r0, r0, r2
    b       1b
2:
    dsb     ish
    bx      lr
.size kp_arm32_clean_dcache_area, .-kp_arm32_clean_dcache_area

.global kp_arm32_flush_dcache_area
.type kp_arm32_flush_dcache_area, %function
kp_arm32_flush_dcache_area:
    cmp     r1, #0
    bxeq    lr
    add     r1, r0, r1                  /* exclusive end */
    mrc     p15, 0, r2, c0, c0, 1      /* CTR */
    ubfx    r2, r2, #16, #4            /* DminLine */
    mov     r3, #4
    lsl     r2, r3, r2                 /* line bytes */
    sub     r3, r2, #1
    bic     r0, r0, r3
3:
    cmp     r0, r1
    bhs     4f
    mcr     p15, 0, r0, c7, c14, 1     /* DCCIMVAC: clean+invalidate to PoC */
    add     r0, r0, r2
    b       3b
4:
    dsb     ish
    bx      lr
.size kp_arm32_flush_dcache_area, .-kp_arm32_flush_dcache_area

.global kp_arm32_flush_icache_range
.type kp_arm32_flush_icache_range, %function
kp_arm32_flush_icache_range:
    cmp     r1, r0
    bls     8f
    push    {r4, lr}
    mov     r4, r1                      /* preserve exclusive end */

    /* First make modified instructions visible to the point of unification. */
    mrc     p15, 0, r2, c0, c0, 1      /* CTR */
    ubfx    r2, r2, #16, #4            /* DminLine */
    mov     r3, #4
    lsl     r2, r3, r2
    sub     r3, r2, #1
    bic     r0, r0, r3
5:
    cmp     r0, r4
    bhs     6f
    mcr     p15, 0, r0, c7, c10, 1     /* DCCMVAU */
    add     r0, r0, r2
    b       5b
6:
    dsb     ish

    /* Then invalidate every affected instruction-cache line. */
    mov     r0, r4
    mrc     p15, 0, r2, c0, c0, 1
    and     r2, r2, #0xf               /* IminLine */
    mov     r3, #4
    lsl     r2, r3, r2
    sub     r3, r2, #1
    bic     r0, r0, r3
    /* Reconstruct the aligned start from the caller's start and line size. */
    /* r4 is end; use the original start saved on stack. */
    ldr     r1, [sp, #0]
    bic     r1, r1, r3
7:
    cmp     r1, r4
    bhs     9f
    mcr     p15, 0, r1, c7, c5, 1     /* ICIMVAU */
    add     r1, r1, r2
    b       7b
9:
    dsb     ish
    isb
    pop     {r4, pc}
8:
    bx      lr
.size kp_arm32_flush_icache_range, .-kp_arm32_flush_icache_range

.section .note.GNU-stack,"",%progbits
