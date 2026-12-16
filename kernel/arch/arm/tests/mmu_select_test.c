/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Host tests for the pure ARMv7 TTBR selection policy. */
#include <assert.h>
#include <stdint.h>
#include "mmu.h"

static void test_register_read_failure_clears_state(void)
{
#if !defined(__arm__)
    struct arm32_mmu_state state = {
        .ttbr0 = 0x12345678ull,
        .ttbr1 = 0xabcdef00ull,
        .ttbcr = 0x80000007u,
        .sctlr = 1u,
        .dacr = 0xffffffffu,
        .n = 7u,
        .format = ARM32_TRANSLATION_LPAE,
    };
    assert(arm32_read_mmu_state(&state) == -1);
    assert(state.ttbr0 == 0u && state.ttbr1 == 0u &&
           state.ttbcr == 0u && state.sctlr == 0u &&
           state.dacr == 0u && state.n == 0u &&
           state.format == 0u);
#endif
}

static void test_mmu_enable_state(void)
{
    struct arm32_mmu_state s = { .sctlr = 0 };
    assert(arm32_mmu_is_enabled(&s) == 0);
    s.sctlr = 1u;
    assert(arm32_mmu_is_enabled(&s) != 0);
    s.sctlr = 0x80000001u;
    assert(arm32_mmu_is_enabled(&s) != 0);
    assert(arm32_mmu_is_enabled(0) == 0);
}

static void test_short_descriptor_boundaries(void)
{
    struct arm32_mmu_state s = {
        .ttbr0 = 0x12345fffu,
        .ttbr1 = 0x23456fffu,
        .n = 0,
        .format = ARM32_TRANSLATION_SHORT_DESC,
    };
    struct arm32_mmu_root r = {0};

    /* N=0 disables TTBR1 and requires a 16 KiB TTBR0 root. */
    assert(arm32_select_mmu_root(&s, 0xffffffffu, &r) == 0);
    assert(r.pa == 0x12344000ull);
    assert(r.from_ttbr1 == 0);
    assert(r.va_start == 0u && r.va_end == (1ull << 32));

    /* N=1: the split is 0x80000000; TTBR0 alignment is 8 KiB. */
    s.n = 1;
    s.ttbcr = 1u;
    assert(arm32_select_mmu_root(&s, 0x7fffffffu, &r) == 0);
    assert(r.pa == 0x12344000ull);
    assert(r.from_ttbr1 == 0);
    assert(r.va_start == 0u && r.va_end == 0x80000000ull);
    assert(arm32_select_mmu_root(&s, 0x80000000u, &r) == 0);
    assert(r.pa == 0x23454000ull);
    assert(r.from_ttbr1 == 1);

    /* N=7: the split is 0x02000000; TTBR0 alignment is 128 bytes. */
    s.n = 7;
    s.ttbcr = 7u;
    assert(arm32_select_mmu_root(&s, 0x01ffffffu, &r) == 0);
    assert(r.pa == 0x12345f80ull);
    assert(r.from_ttbr1 == 0);
    assert(arm32_select_mmu_root(&s, 0x02000000u, &r) == 0);
    assert(r.pa == 0x23454000ull);
    assert(r.from_ttbr1 == 1);
}

static void test_zero_physical_root_is_valid(void)
{
    struct arm32_mmu_state s = {
        .ttbr0 = 0x000000000000003fu,
        .ttbr1 = 0x20000000ull,
        .n = 0,
        .format = ARM32_TRANSLATION_SHORT_DESC,
    };
    struct arm32_mmu_root r = { .pa = 0xdeadbeefull };

    /* TTBR0 may point at a first-level table based at physical address zero. */
    assert(arm32_select_mmu_root(&s, 0x12345678u, &r) == 0);
    assert(r.pa == 0);
    assert(r.from_ttbr1 == 0);
}

static void test_lpae_root_selection(void)
{
    struct arm32_mmu_state s = {
        .ttbr0 = 0x000000012345001full,
        .ttbr1 = 0x000000023456001full,
        .ttbcr = (1u << 31),
        .format = ARM32_TRANSLATION_LPAE,
    };
    struct arm32_mmu_root r = {0};

    /* No split: TTBR0 covers the complete 32-bit VA space. */
    assert(arm32_select_mmu_root(&s, 0xffffffffu, &r) == 0);
    assert(r.pa == 0x123450000ull && r.table_size == 32u);
    assert(r.alignment == 32u && r.start_level == 1u && !r.from_ttbr1);

    /* T0SZ=1 splits at 0x80000000; TTBR1 retains its full 4-entry root. */
    s.ttbcr = (1u << 31) | 1u;
    assert(arm32_select_mmu_root(&s, 0x7fffffffu, &r) == 0);
    assert(r.from_ttbr1 == 0 && r.table_size == 16u && r.start_level == 1u);
    assert(arm32_select_mmu_root(&s, 0x80000000u, &r) == 0);
    assert(r.from_ttbr1 == 1 && r.table_size == 32u && r.va_base == 0u);

    /* T1SZ=2 selects a 1 GiB TTBR1 region and a 4 KiB L2 root. */
    s.ttbcr = (1u << 31) | (2u << 16);
    assert(arm32_select_mmu_root(&s, 0xbfffffffu, &r) == 0);
    assert(r.from_ttbr1 == 0 && r.table_size == 32u);
    assert(arm32_select_mmu_root(&s, 0xc0000000u, &r) == 0);
    assert(r.from_ttbr1 == 1 && r.va_base == 0xc0000000u);
    assert(r.va_start == 0xc0000000ull && r.va_end == (1ull << 32));
    assert(r.table_size == 4096u && r.alignment == 4096u);
    assert(r.start_level == 2u && r.txsz == 2u);

    /* Two nonzero sizes leave a gap which must not be mapped by either root. */
    s.ttbcr = (1u << 31) | 2u | (2u << 16);
    assert(arm32_select_mmu_root(&s, 0x3fffffffu, &r) == 0);
    assert(r.from_ttbr1 == 0 && r.start_level == 2u);
    assert(arm32_select_mmu_root(&s, 0x40000000u, &r) == -2);
    assert(arm32_select_mmu_root(&s, 0xbfffffffu, &r) == -2);
    assert(arm32_select_mmu_root(&s, 0xc0000000u, &r) == 0);
    assert(r.from_ttbr1 == 1 && r.start_level == 2u);

    /* T1SZ=0 makes TTBR1 the complement of a nonzero T0SZ range. */
    s.ttbcr = (1u << 31) | 1u;
    assert(arm32_select_mmu_root(&s, 0x80000000u, &r) == 0);
    assert(r.from_ttbr1 == 1u && r.txsz == 0u);
    assert(r.va_start == 0x80000000ull && r.va_end == (1ull << 32));
    assert(r.va_base == 0u && r.table_size == 32u);

    /* T0SZ=7, T1SZ=0: TTBR1 is the high complement of the 32 MiB
     * TTBR0 region and retains a full four-entry L1 table. */
    s.ttbcr = (1u << 31) | 7u;
    assert(arm32_select_mmu_root(&s, 0x02000000u, &r) == 0);
    assert(r.from_ttbr1 == 1u && r.txsz == 0u);
    assert(r.va_start == 0x02000000ull && r.va_end == (1ull << 32));
    assert(r.va_base == 0u && r.table_size == 32u);

    /* TxSZ=7 uses a 128-byte truncated L2 root. */
    s.ttbcr = (1u << 31) | 7u;
    assert(arm32_select_mmu_root(&s, 0x01ffffffu, &r) == 0);
    assert(r.table_size == 128u && r.alignment == 128u);
    assert(r.start_level == 2u);
}

static void test_reject_unsupported_or_invalid_state(void)
{
    struct arm32_mmu_state s = {
        .ttbr0 = 0x10000000ull,
        .ttbr1 = 0x20000000ull,
        .n = 0,
        .format = ARM32_TRANSLATION_LPAE,
    };
    struct arm32_mmu_root r = {0};

    /* LPAE TTBCR bits[6:3] are RES0; reject a reserved encoding. */
    s.ttbcr = (1u << 31) | (1u << 3);
    assert(arm32_select_mmu_root(&s, 0xc0000000u, &r) == -1);

    s.format = ARM32_TRANSLATION_SHORT_DESC;
    s.n = 8;
    s.ttbcr = 8u;
    assert(arm32_select_mmu_root(&s, 0, &r) == -1);
    s.n = 0;
    s.ttbcr = 0u;
    s.format = ARM32_TRANSLATION_LPAE;
    assert(arm32_select_mmu_root(&s, 0xc0000000u, &r) == -1);

    s.n = 0;
    s.ttbcr = 0u;
    s.format = 0xff;
    assert(arm32_select_mmu_root(&s, 0, &r) == -1);
    assert(arm32_select_mmu_root(&s, 0, 0) == -1);
}

static void test_root_output_cleared_on_error(void)
{
    struct arm32_mmu_state state = {0};
    struct arm32_mmu_root root = {
        .pa = 1, .table_size = 2, .alignment = 4, .va_base = 5,
        .va_start = 6, .va_end = 7, .format = 1, .from_ttbr1 = 1,
        .start_level = 2, .txsz = 3,
    };

    state.format = ARM32_TRANSLATION_LPAE;
    state.ttbcr = (1u << 31) | (2u << 16) | 2u;
    /* T0SZ=1 and T1SZ=1 leave a gap between the two regions. */
    assert(arm32_select_mmu_root(&state, 0x70000000u, &root) == -2);
    assert(root.pa == 0u && root.table_size == 0u &&
           root.alignment == 0u && root.va_base == 0u &&
           root.va_start == 0u && root.va_end == 0u &&
           root.format == 0u && root.from_ttbr1 == 0u &&
           root.start_level == 0u && root.txsz == 0u);

    root.pa = 99;
    assert(arm32_select_mmu_root(0, 0, &root) == -1);
    assert(root.pa == 0u && root.table_size == 0u);
}

int main(void)
{
    test_root_output_cleared_on_error();
    test_register_read_failure_clears_state();
    test_mmu_enable_state();
    test_short_descriptor_boundaries();
    test_zero_physical_root_is_valid();
    test_lpae_root_selection();
    test_reject_unsupported_or_invalid_state();
    return 0;
}
