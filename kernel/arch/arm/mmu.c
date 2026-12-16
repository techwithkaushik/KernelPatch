/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "mmu.h"

#define ARM32_TTBCR_EAE       (1u << 31)
#define ARM32_TTBCR_T0SZ_MASK 0x7u
#define ARM32_TTBCR_T1SZ_MASK (0x7u << 16)

int arm32_read_mmu_state(struct arm32_mmu_state *state)
{
    uint32_t ttbcr, sctlr, dacr;
    uint64_t ttbr0, ttbr1;

    if (!state)
        return -1;
    /* A failed/unsupported register read must never leave stale MMU state. */
    *state = (struct arm32_mmu_state){0};
#if !defined(__arm__)
    (void)ttbcr; (void)sctlr; (void)dacr; (void)ttbr0; (void)ttbr1;
    return -1;
#else
    __asm__ volatile("mrc p15, 0, %0, c1, c0, 0" : "=r"(sctlr) : : "memory");
    __asm__ volatile("mrc p15, 0, %0, c3, c0, 0" : "=r"(dacr) : : "memory");
    __asm__ volatile("mrc p15, 0, %0, c2, c0, 2" : "=r"(ttbcr) : : "memory");
    if (ttbcr & ARM32_TTBCR_EAE) {
        __asm__ volatile("mrrc p15, 0, %Q0, %R0, c2" : "=r"(ttbr0) : : "memory");
        __asm__ volatile("mrrc p15, 1, %Q0, %R0, c2" : "=r"(ttbr1) : : "memory");
    } else {
        uint32_t t0, t1;
        __asm__ volatile("mrc p15, 0, %0, c2, c0, 0" : "=r"(t0) : : "memory");
        __asm__ volatile("mrc p15, 0, %0, c2, c0, 1" : "=r"(t1) : : "memory");
        ttbr0 = t0;
        ttbr1 = t1;
    }
    state->ttbcr = ttbcr;
    state->sctlr = sctlr;
    state->dacr = dacr;
    state->ttbr0 = ttbr0;
    state->ttbr1 = ttbr1;
    state->n = (uint8_t)(ttbcr & 7u);
    state->format = (ttbcr & ARM32_TTBCR_EAE)
                        ? ARM32_TRANSLATION_LPAE
                        : ARM32_TRANSLATION_SHORT_DESC;
    return 0;
#endif
}

int arm32_mmu_is_enabled(const struct arm32_mmu_state *state)
{
    return state && (state->sctlr & 1u) != 0u;
}

static int arm32_select_lpae_root(const struct arm32_mmu_state *state,
                                  uint32_t va, struct arm32_mmu_root *root)
{
    uint32_t t0 = state->ttbcr & ARM32_TTBCR_T0SZ_MASK;
    uint32_t t1 = (state->ttbcr & ARM32_TTBCR_T1SZ_MASK) >> 16;
    uint32_t txsz;
    uint64_t low_end = 0;
    uint64_t high_start = 0;
    uint64_t region_size;
    uint64_t raw;
    uint32_t x;

    if (t0 > 7u || t1 > 7u)
        return -1;

    if (t0 == 0u && t1 == 0u) {
        txsz = 0u;
        raw = state->ttbr0;
        root->from_ttbr1 = 0u;
        root->va_base = 0u;
        root->va_start = 0u;
        root->va_end = 1ull << 32;
    } else {
        if (t0 != 0u)
            low_end = 1ull << (32u - t0);
        if (t1 != 0u) {
            region_size = 1ull << (32u - t1);
            high_start = (1ull << 32) - region_size;
        }

        if (t0 != 0u && (uint64_t)va < low_end) {
            txsz = t0;
            raw = state->ttbr0;
            root->from_ttbr1 = 0u;
            root->va_base = 0u;
            root->va_start = 0u;
            root->va_end = low_end;
        } else if (t1 != 0u && (uint64_t)va >= high_start) {
            txsz = t1;
            raw = state->ttbr1;
            root->from_ttbr1 = 1u;
            root->va_base = (uint32_t)high_start;
            root->va_start = high_start;
            root->va_end = 1ull << 32;
        } else if (t0 == 0u && t1 != 0u) {
            txsz = 0u;
            raw = state->ttbr0;
            root->from_ttbr1 = 0u;
            root->va_base = 0u;
            root->va_start = 0u;
            root->va_end = high_start;
        } else if (t0 != 0u && t1 == 0u) {
            txsz = 0u;
            raw = state->ttbr1;
            root->from_ttbr1 = 1u;
            root->va_base = 0u;
            root->va_start = low_end;
            root->va_end = 1ull << 32;
        } else {
            return -2;
        }
    }

    /* ARM ARM B4-1723: x=5-TxSZ for TxSZ<=1, else x=14-TxSZ. */
    x = txsz > 1u ? 14u - txsz : 5u - txsz;
    root->alignment = 1u << x;
    root->table_size = root->alignment;
    root->pa = raw & 0x000000ffffffffffull &
               ~((uint64_t)root->alignment - 1ull);
    root->format = ARM32_TRANSLATION_LPAE;
    root->start_level = txsz >= 2u ? 2u : 1u;
    root->txsz = (uint8_t)txsz;
    return 0;
}

int arm32_select_mmu_root(const struct arm32_mmu_state *state,
                          uint32_t va, struct arm32_mmu_root *root)
{
    uint64_t raw;
    uint64_t alignment_mask;
    uint8_t use_ttbr1;

    if (root)
        *root = (struct arm32_mmu_root){0};
    if (!state || !root)
        return -1;
    if (state->format == ARM32_TRANSLATION_LPAE) {
        /*
         * In the ARMv7 LPAE TTBCR format bits[6:3] are RES0.
         * Do not interpret reserved encodings as a valid table regime.
         */
        if ((state->ttbcr & (0x0fu << 3)) != 0u ||
            (state->ttbcr & ARM32_TTBCR_EAE) == 0u)
            return -1;
        return arm32_select_lpae_root(state, va, root);
    }
    if (state->format != ARM32_TRANSLATION_SHORT_DESC ||
        (state->ttbcr & ARM32_TTBCR_EAE) != 0u ||
        state->n > 7u || state->n != (state->ttbcr & 7u))
        return -1;

    use_ttbr1 = state->n != 0u &&
                (va >> (32u - state->n)) != 0u;
    raw = use_ttbr1 ? state->ttbr1 : state->ttbr0;
    {
        unsigned int shift = use_ttbr1 ? 14u : (14u - state->n);
        alignment_mask = ~((1ull << shift) - 1ull);
        root->pa = raw & alignment_mask & 0xffffffffull;
        root->alignment = 1u << shift;
        root->table_size = root->alignment;
        root->va_base = 0u;
        root->start_level = 1u;
        root->txsz = state->n;
    }
    root->format = ARM32_TRANSLATION_SHORT_DESC;
    root->from_ttbr1 = use_ttbr1;
    root->va_start = use_ttbr1 ? (state->n ? (1ull << (32u - state->n)) : 0u) : 0u;
    root->va_end = use_ttbr1 ? (1ull << 32) :
                   (state->n ? (1ull << (32u - state->n)) : (1ull << 32));
    return 0;
}
