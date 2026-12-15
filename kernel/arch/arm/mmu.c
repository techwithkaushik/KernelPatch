/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "mmu.h"

#define ARM32_TTBCR_EAE (1u << 31)
#define ARM32_TTBR_SHORT_TTBR1_MASK 0xffffc000ull

int arm32_read_mmu_state(struct arm32_mmu_state *state)
{
    uint32_t ttbcr;
    uint64_t ttbr0;
    uint64_t ttbr1;

    if (!state)
        return -1;

#if !defined(__arm__)
    /* The register snapshot is privileged ARMv7 code. Keep the pure selector
     * host-testable without pretending host registers represent an ARM MMU. */
    (void)ttbcr;
    (void)ttbr0;
    (void)ttbr1;
    return -1;
#else
    /* ARMv7-A CP15 c2: TTBCR, TTBR0 and TTBR1. MRRC reads both halves
     * of the 64-bit register and is required for LPAE physical addresses. */
    __asm__ volatile("mrc p15, 0, %0, c2, c0, 2"
                     : "=r"(ttbcr) : : "memory");
    __asm__ volatile("mrrc p15, 0, %Q0, %R0, c2"
                     : "=r"(ttbr0) : : "memory");
    __asm__ volatile("mrrc p15, 1, %Q0, %R0, c2"
                     : "=r"(ttbr1) : : "memory");

    state->ttbcr = ttbcr;
    state->ttbr0 = ttbr0;
    state->ttbr1 = ttbr1;
    state->n = (uint8_t)(ttbcr & 7u);
    state->format = (ttbcr & ARM32_TTBCR_EAE)
                        ? ARM32_TRANSLATION_LPAE
                        : ARM32_TRANSLATION_SHORT_DESC;
    return 0;
#endif
}

int arm32_select_mmu_root(const struct arm32_mmu_state *state,
                          uint32_t va, struct arm32_mmu_root *root)
{
    uint64_t raw;
    uint64_t alignment_mask;
    uint8_t use_ttbr1;

    if (!state || !root || state->n > 7u)
        return -1;
    if (state->format != ARM32_TRANSLATION_SHORT_DESC &&
        state->format != ARM32_TRANSLATION_LPAE)
        return -1;

    /* LPAE uses T0SZ/T1SZ address-size fields and a different root-table
     * layout. Until the walker supports truncated L1 roots and the full
     * TTBR1 split, refuse to guess which root applies. */
    if (state->format == ARM32_TRANSLATION_LPAE)
        return -2;

    /* In short-descriptor mode TTBCR.N partitions the 32-bit VA space.
     * N=0 means TTBR0 covers the complete VA space and TTBR1 is not used. */
    use_ttbr1 = state->n != 0u &&
                (va >> (32u - state->n)) != 0u;
    raw = use_ttbr1 ? state->ttbr1 : state->ttbr0;

    if (state->format == ARM32_TRANSLATION_SHORT_DESC) {
        /* TTBR1 is always 16 KiB aligned. TTBR0 alignment shrinks with N. */
        unsigned int align_shift = use_ttbr1 ? 14u : (14u - state->n);
        alignment_mask = ~((1ull << align_shift) - 1ull);
        root->pa = raw & alignment_mask & 0xffffffffull;
    }

    root->format = state->format;
    root->from_ttbr1 = use_ttbr1;
    /* Physical address zero is valid for a translation-table base. */
    return 0;
}
