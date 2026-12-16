/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * ARMv7-A cache maintenance primitives.
 *
 * Architecture backend for the shared cache API.
 * AAPCS32: r0=start/address, r1=length or end (exclusive).
 */
.syntax unified
.arm
.text
.align 2

.global __arm32_flush_icache_all
.type __arm32_flush_icache_all, %function
__arm32_flush_icache_all:
    mov     r0, #0
    mcr     p15, 0, r0, c7, c5, 0      /* ICIALLU */
    dsb     ish
    isb
    bx      lr
.size __arm32_flush_icache_all, .-__arm32_flush_icache_all

/*
 * Invalidate the unified TLB on all inner-shareable observers.
 * The caller must complete any page-table writes before calling this helper.
 */
.global __arm32_flush_tlb_all
.type __arm32_flush_tlb_all, %function
__arm32_flush_tlb_all:
    mov     r0, #0
    dsb     ishst
    mcr     p15, 0, r0, c8, c3, 0      /* TLBIALLIS */
    dsb     ish
    isb
    bx      lr
.size __arm32_flush_tlb_all, .-__arm32_flush_tlb_all

/*
 * Invalidate only the executing PE's unified TLB. Kept distinct from the
 * inner-shareable broadcast helper above for callers that explicitly request
 * local maintenance.
 */
.global __arm32_flush_tlb_local
.type __arm32_flush_tlb_local, %function
__arm32_flush_tlb_local:
    mov     r0, #0
    dsb     ishst
    mcr     p15, 0, r0, c8, c7, 0      /* TLBIALL */
    dsb     ish
    isb
    bx      lr
.size __arm32_flush_tlb_local, .-__arm32_flush_tlb_local

.global __kp_arm32_clean_dcache_area
.type __kp_arm32_clean_dcache_area, %function
__kp_arm32_clean_dcache_area:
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
.size __kp_arm32_clean_dcache_area, .-__kp_arm32_clean_dcache_area

.global __flush_dcache_area
.type __flush_dcache_area, %function
__flush_dcache_area:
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
.size __flush_dcache_area, .-__flush_dcache_area

.global flush_icache_range
.type flush_icache_range, %function
flush_icache_range:
    cmp     r1, r0
    bls     8f
    push    {r4, r5, lr}
    mov     r4, r1                      /* preserve exclusive end */
    mov     r5, r0                      /* preserve original start */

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
    mrc     p15, 0, r2, c0, c0, 1
    and     r2, r2, #0xf               /* IminLine */
    mov     r3, #4
    lsl     r2, r3, r2
    sub     r3, r2, #1
    bic     r0, r0, r3
    /* Align the original start using the I-cache line size. */
    bic     r1, r5, r3
7:
    cmp     r1, r4
    bhs     9f
    mcr     p15, 0, r1, c7, c5, 1     /* ICIMVAU */
    add     r1, r1, r2
    b       7b
9:
    dsb     ish
    isb
    pop     {r4, r5, lr}
    bx      lr
8:
    bx      lr
.size flush_icache_range, .-flush_icache_range


/*
 * flush_cache_all()
 *
 * Clean + invalidate every data/unified cache level by set/way, then
 * invalidate the instruction cache. CLIDR/CCSIDR are used so the code does
 * not assume a particular L1/L2 size or associativity.
 */
.global flush_cache_all
.type flush_cache_all, %function
flush_cache_all:
    push    {r4-r11, lr}
    mrc     p15, 1, r4, c0, c0, 1      /* CLIDR */
    ubfx    r1, r4, #24, #3            /* LoC: levels of coherency */
    mov     r2, #0                     /* cache level */

1:
    cmp     r2, r1
    bhs     6f

    add     r5, r2, r2, lsl #1         /* CLIDR cache type shift: level * 3 */
    lsr     r6, r4, r5
    and     r6, r6, #7                /* cache type */
    cmp     r6, #2                    /* data, separate or unified cache? */
    blo     5f
    cmp     r6, #4
    bhi     5f

    lsl     r3, r2, #1                 /* CSSELR: data/unified, level */
    mcr     p15, 2, r3, c0, c0, 0
    isb
    mrc     p15, 1, r12, c0, c0, 0     /* CCSIDR */

    and     r5, r12, #7
    add     r5, r5, #4                 /* line shift */
    ubfx    r6, r12, #3, #10           /* ways - 1 */
    ubfx    r7, r12, #13, #15          /* sets - 1 */
    clz     r8, r6                     /* way shift */

    mov     r9, r7
2:
    mov     r10, r6
3:
    lsl     r11, r10, r8
    lsl     r12, r9, r5
    orr     r11, r11, r12
    orr     r11, r11, r3
    mcr     p15, 0, r11, c7, c14, 2   /* DCCISW */
    subs    r10, r10, #1
    bge     3b
    subs    r9, r9, #1
    bge     2b

5:
    add     r2, r2, #1
    b       1b

6:
    mov     r0, #0
    mcr     p15, 2, r0, c0, c0, 0      /* restore L1 data cache selection */
    dsb     ish
    mcr     p15, 0, r0, c7, c5, 0      /* ICIALLU */
    dsb     ish
    isb
    pop     {r4-r11, pc}
.size flush_cache_all, .-flush_cache_all

.section .note.GNU-stack,"",%progbits
