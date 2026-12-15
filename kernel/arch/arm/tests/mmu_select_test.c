/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Host tests for the pure ARMv7 TTBR selection policy. */
#include <assert.h>
#include <stdint.h>
#include "mmu.h"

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

    /* N=1: the split is 0x80000000; TTBR0 alignment is 8 KiB. */
    s.n = 1;
    assert(arm32_select_mmu_root(&s, 0x7fffffffu, &r) == 0);
    assert(r.pa == 0x12344000ull);
    assert(r.from_ttbr1 == 0);
    assert(arm32_select_mmu_root(&s, 0x80000000u, &r) == 0);
    assert(r.pa == 0x23454000ull);
    assert(r.from_ttbr1 == 1);

    /* N=7: the split is 0x02000000; TTBR0 alignment is 128 bytes. */
    s.n = 7;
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

static void test_reject_unsupported_or_invalid_state(void)
{
    struct arm32_mmu_state s = {
        .ttbr0 = 0x10000000ull,
        .ttbr1 = 0x20000000ull,
        .n = 0,
        .format = ARM32_TRANSLATION_LPAE,
    };
    struct arm32_mmu_root r = {0};

    /* LPAE is deliberately refused until reduced L1 roots are represented. */
    assert(arm32_select_mmu_root(&s, 0xc0000000u, &r) == -2);

    s.format = ARM32_TRANSLATION_SHORT_DESC;
    s.n = 8;
    assert(arm32_select_mmu_root(&s, 0, &r) == -1);

    s.n = 0;
    s.format = 0xff;
    assert(arm32_select_mmu_root(&s, 0, &r) == -1);
    assert(arm32_select_mmu_root(&s, 0, 0) == -1);
}

int main(void)
{
    test_mmu_enable_state();
    test_short_descriptor_boundaries();
    test_zero_physical_root_is_valid();
    test_reject_unsupported_or_invalid_state();
    return 0;
}
