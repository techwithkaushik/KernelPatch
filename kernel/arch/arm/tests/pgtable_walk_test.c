/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Host-side behavioral tests for the read-only ARMv7 page-table walker.
 * Synthetic physical addresses are translated through the supplied callback;
 * no privileged register access or real kernel memory is involved.
 */
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "pgtable.h"
#include "mmu.h"

extern int arm32_short_desc_translate(uintptr_t root_va, uint32_t va,
                                      arm32_phys_to_virt_fn phys_to_virt,
                                      void *opaque, uint64_t *pa,
                                      uint32_t *leaf_desc);
extern int arm32_lpae_translate(uintptr_t root_va, uint32_t va,
                                arm32_phys_to_virt_fn phys_to_virt,
                                void *opaque, uint64_t *pa,
                                uint64_t *leaf_desc);

#define SHORT_L2_PA 0x10000000ull
#define LPAE_L2_PA  0x30000000ull
#define LPAE_L3_PA  0x30001000ull

static uint32_t short_l1[4096] __attribute__((aligned(16384)));
static uint32_t short_l2[256] __attribute__((aligned(1024)));
static uint64_t lpae_l1[4] __attribute__((aligned(32)));
static uint64_t lpae_l2[512] __attribute__((aligned(4096)));
static uint64_t lpae_l3[512] __attribute__((aligned(4096)));

static int map_pa(uint64_t pa, uint32_t size, uint32_t alignment,
                  uintptr_t *va, void *opaque)
{
    (void)opaque;
    if (!va)
        return -1;
    if (pa == SHORT_L2_PA && size == 1024u && alignment == 1024u) {
        *va = (uintptr_t)short_l2;
        return 0;
    }
    if (pa == LPAE_L2_PA && size == 4096u && alignment == 4096u) {
        *va = (uintptr_t)lpae_l2;
        return 0;
    }
    if (pa == LPAE_L3_PA && size == 4096u && alignment == 4096u) {
        *va = (uintptr_t)lpae_l3;
        return 0;
    }
    *va = 0;
    return -1;
}

static void test_short_sections(void)
{
    uint64_t pa = 0;
    uint32_t leaf = 0;
    const uint32_t va = 0x12345678u;

    memset(short_l1, 0, sizeof(short_l1));
    short_l1[arm32_sd_l1_index(va)] = 0x40000000u | ARM32_SD_L1_SECTION;
    assert(arm32_short_desc_translate((uintptr_t)short_l1, va, map_pa,
           0, &pa, &leaf) == 0);
    assert(pa == 0x40045678ull);
    assert(leaf == (0x40000000u | ARM32_SD_L1_SECTION));

    /* A 16 MiB supersection carries the high PA nibble in descriptor[23:20]. */
    short_l1[arm32_sd_l1_index(va)] =
        0x12a00000u | ARM32_SD_L1_SECTION_SUPER | ARM32_SD_L1_SECTION;
    assert(arm32_short_desc_translate((uintptr_t)short_l1, va, map_pa,
           0, &pa, &leaf) == 0);
    assert(pa == 0xa012345678ull);
}

static void test_short_truncated_ttbr0_root(void)
{
    uint64_t pa = 0;
    const uint32_t va = 0x01ffffffu;
    const struct arm32_mmu_root root = {
        .pa = 0x12345f80ull,
        .table_size = 128u,
        .alignment = 128u,
        .va_base = 0u,
        .va_start = 0u,
        .va_end = 0x02000000ull,
        .format = ARM32_TRANSLATION_SHORT_DESC,
        .from_ttbr1 = 0u,
        .start_level = 1u,
        .txsz = 7u,
    };

    memset(short_l1, 0, sizeof(short_l1));
    short_l1[31] = 0x20000000u | ARM32_SD_L1_SECTION;
    assert(arm32_short_desc_translate_selected(&root, (uintptr_t)short_l1,
           va, map_pa, 0, &pa, 0) == 0);
    assert(pa == 0x200fffffull);

    /* The same selected TTBR0 table cannot address an index beyond its
     * 32-entry truncated root; va is kept within the selected low region. */
    {
        struct arm32_mmu_root malformed = root;
        malformed.table_size = 64u;
        assert(arm32_short_desc_translate_selected(&malformed,
               (uintptr_t)short_l1, va, map_pa, 0, &pa, 0) == -1);
    }
}

static void test_short_coarse_pages(void)
{
    uint64_t pa = 0;
    const uint32_t va = 0x12345678u;
    const unsigned int l1i = arm32_sd_l1_index(va);
    const unsigned int l2i = arm32_sd_l2_index(va);

    memset(short_l1, 0, sizeof(short_l1));
    memset(short_l2, 0, sizeof(short_l2));
    short_l1[l1i] = (uint32_t)SHORT_L2_PA | ARM32_SD_L1_COARSE;
    short_l2[l2i] = 0x20000000u | ARM32_SD_L2_SMALL;
    assert(arm32_short_desc_translate((uintptr_t)short_l1, va, map_pa,
           0, &pa, 0) == 0);
    assert(pa == 0x20000678ull);

    short_l2[l2i] = 0x21000000u | ARM32_SD_L2_LARGE;
    assert(arm32_short_desc_translate((uintptr_t)short_l1, va, map_pa,
           0, &pa, 0) == 0);
    assert(pa == 0x21005678ull);

    short_l1[l1i] = 0;
    assert(arm32_short_desc_translate((uintptr_t)short_l1, va, map_pa,
           0, &pa, 0) == -2);
}

static void test_lpae_selected_truncated_root(void)
{
    uint64_t pa = 0, leaf = 0;
    const struct arm32_mmu_root root = {
        .pa = 0x234560000ull,
        .table_size = 4096u,
        .alignment = 4096u,
        .va_base = 0xc0000000u,
        .va_start = 0xc0000000ull,
        .va_end = 1ull << 32,
        .format = ARM32_TRANSLATION_LPAE,
        .from_ttbr1 = 1u,
        .start_level = 2u,
        .txsz = 2u,
    };
    const uint32_t va = 0xc0001234u;

    memset(lpae_l2, 0, sizeof(lpae_l2));
    memset(lpae_l3, 0, sizeof(lpae_l3));

    /* A selected L2 root may terminate directly in a 2 MiB block. */
    lpae_l2[0] = 0x60000000ull | ARM32_LPAE_DESC_BLOCK;
    assert(arm32_lpae_translate_selected(&root, (uintptr_t)lpae_l2, va,
           map_pa, 0, &pa, &leaf) == 0);
    assert(pa == 0x60001234ull);
    assert(leaf == lpae_l2[0]);

    /* Or continue through an L3 table and resolve a 4 KiB page. */
    lpae_l2[0] = LPAE_L3_PA | ARM32_LPAE_DESC_TABLE;
    lpae_l3[arm32_lpae_l3_index(va)] =
        0x70001000ull | ARM32_LPAE_DESC_PAGE;
    assert(arm32_lpae_translate_selected(&root, (uintptr_t)lpae_l2, va,
           map_pa, 0, &pa, &leaf) == 0);
    assert(pa == 0x70001234ull);

    /* T1SZ=7: high 32 MiB window starts at 0xfe000000. The
     * 128-byte L2 root uses a region-relative index (entry zero here). */
    {
        struct arm32_mmu_root small = root;
        small.table_size = 128u;
        small.alignment = 128u;
        small.va_base = 0xfe000000u;
        small.va_start = 0xfe000000ull;
        small.va_end = 1ull << 32;
        small.txsz = 7u;
        lpae_l2[0] = 0x62000000ull | ARM32_LPAE_DESC_BLOCK;
        assert(arm32_lpae_translate_selected(&small, (uintptr_t)lpae_l2,
               0xfe001234u, map_pa, 0, &pa, 0) == 0);
        assert(pa == 0x62001234ull);
        assert(arm32_lpae_translate_selected(&small, (uintptr_t)lpae_l2,
               0xfdffffffu, map_pa, 0, &pa, 0) == -1);
        /* This VA is inside the selected 32 MiB root; entry 1 is empty,
         * so the correct result is UNMAPPED (-2), not INVALID (-1). */
        assert(arm32_lpae_translate_selected(&small, (uintptr_t)lpae_l2,
               0xfe200000u, map_pa, 0, &pa, 0) == -2);
    }
}

static void test_lpae_split_boundary_blocks(void)
{
    uint64_t pa = 0;
    struct arm32_mmu_root low = {
        .table_size = 32u, .alignment = 32u, .va_base = 0u,
        .va_start = 0u, .va_end = 0xfe000000ull,
        .format = ARM32_TRANSLATION_LPAE, .start_level = 1u, .txsz = 0u,
    };
    struct arm32_mmu_root high = {
        .table_size = 32u, .alignment = 32u, .va_base = 0u,
        .va_start = 0x02000000ull, .va_end = 1ull << 32,
        .format = ARM32_TRANSLATION_LPAE, .from_ttbr1 = 1u,
        .start_level = 1u, .txsz = 0u,
    };

    /* T1SZ=7 leaves a 32 MiB TTBR1 window. A 1 GiB L1 block
     * selected through TTBR0 would overlap the TTBR1 region. */
    memset(lpae_l1, 0, sizeof(lpae_l1));
    lpae_l1[3] = 0xc0000000ull | ARM32_LPAE_DESC_BLOCK;
    assert(arm32_lpae_translate_selected(&low, (uintptr_t)lpae_l1,
           0xfd001234u, map_pa, 0, &pa, 0) == -1);

    /* Conversely, T0SZ=7 makes TTBR1 the high complement. An L1
     * block beginning below the split must not be accepted. */
    memset(lpae_l1, 0, sizeof(lpae_l1));
    lpae_l1[0] = 0x40000000ull | ARM32_LPAE_DESC_BLOCK;
    assert(arm32_lpae_translate_selected(&high, (uintptr_t)lpae_l1,
           0x02001234u, map_pa, 0, &pa, 0) == -1);
}

static void test_walk_outputs_clear_on_failure(void)
{
    uint64_t pa = 0xfeedfaceull;
    uint64_t leaf64 = 0xfeedfaceull;
    uint32_t leaf32 = 0xfeedfaceu;
    struct arm32_mmu_root short_root = {
        .table_size = 128u, .alignment = 128u,
        .va_start = 0u, .va_end = 0x02000000ull,
        .format = ARM32_TRANSLATION_SHORT_DESC,
        .start_level = 1u, .txsz = 7u,
    };
    struct arm32_mmu_root lpae_root = {
        .table_size = 128u, .alignment = 128u,
        .va_base = 0xfe000000u, .va_start = 0xfe000000ull,
        .va_end = 1ull << 32, .format = ARM32_TRANSLATION_LPAE,
        .from_ttbr1 = 1u, .start_level = 2u, .txsz = 7u,
    };

    assert(arm32_short_desc_translate_selected(&short_root,
           (uintptr_t)short_l1, 0x02000000u, map_pa, 0,
           &pa, &leaf32) == -1);
    assert(pa == 0u && leaf32 == 0u);

    pa = 0xfeedfaceull;
    leaf64 = 0xfeedfaceull;
    assert(arm32_lpae_translate_selected(&lpae_root,
           (uintptr_t)lpae_l2, 0xfdffffffu, map_pa, 0,
           &pa, &leaf64) == -1);
    assert(pa == 0u && leaf64 == 0u);

    pa = 0xfeedfaceull;
    leaf64 = 0xfeedfaceull;
    assert(arm32_lpae_translate_selected(&lpae_root,
           (uintptr_t)lpae_l2, 0xfe000000u, map_pa, 0,
           &pa, &leaf64) == -2);
    assert(pa == 0u && leaf64 == 0u);
}

static void test_short_rejected_mapping_clears_outputs(void)
{
    uint64_t pa = 0xfeedfaceull;
    uint32_t leaf = 0xfeedfaceu;
    const uint32_t va = 0x01f45678u;
    const struct arm32_mmu_root root = {
        .table_size = 128u,
        .alignment = 128u,
        .va_start = 0u,
        /* Deliberately malformed/truncated boundary inside the section. */
        .va_end = 0x01f80000ull,
        .format = ARM32_TRANSLATION_SHORT_DESC,
        .start_level = 1u,
        .txsz = 7u,
    };

    memset(short_l1, 0, sizeof(short_l1));
    short_l1[arm32_sd_l1_index(va)] =
        0x01f00000u | ARM32_SD_L1_SECTION;
    assert(arm32_short_desc_translate_selected(&root,
           (uintptr_t)short_l1, va, map_pa, 0, &pa, &leaf) == -1);
    assert(pa == 0u && leaf == 0u);
}

static void test_lpae_walk(void)
{
    uint64_t pa = 0, leaf = 0;
    const uint32_t va = 0x40001234u;

    memset(lpae_l1, 0, sizeof(lpae_l1));
    memset(lpae_l2, 0, sizeof(lpae_l2));
    memset(lpae_l3, 0, sizeof(lpae_l3));

    /* 1 GiB L1 block. */
    lpae_l1[arm32_lpae_l1_index(va)] = 0x80000000ull | ARM32_LPAE_DESC_BLOCK;
    assert(arm32_lpae_translate((uintptr_t)lpae_l1, va, map_pa,
           0, &pa, &leaf) == 0);
    assert(pa == 0x80001234ull);
    assert(leaf == lpae_l1[1]);

    /* L1 table -> 2 MiB L2 block. */
    lpae_l1[1] = LPAE_L2_PA | ARM32_LPAE_DESC_TABLE;
    lpae_l2[arm32_lpae_l2_index(va)] =
        0x60000000ull | ARM32_LPAE_DESC_BLOCK;
    assert(arm32_lpae_translate((uintptr_t)lpae_l1, va, map_pa,
           0, &pa, 0) == 0);
    assert(pa == 0x60001234ull);

    /* L1 table -> L2 table -> 4 KiB L3 page. */
    lpae_l2[arm32_lpae_l2_index(va)] = LPAE_L3_PA | ARM32_LPAE_DESC_TABLE;
    lpae_l3[arm32_lpae_l3_index(va)] =
        0x70000000ull | ARM32_LPAE_DESC_PAGE;
    assert(arm32_lpae_translate((uintptr_t)lpae_l1, va, map_pa,
           0, &pa, &leaf) == 0);
    assert(pa == 0x70000234ull);
    assert(leaf == lpae_l3[arm32_lpae_l3_index(va)]);

    lpae_l1[1] = 0;
    assert(arm32_lpae_translate((uintptr_t)lpae_l1, va, map_pa,
           0, &pa, 0) == -2);
}

int main(void)
{
    test_short_sections();
    test_short_truncated_ttbr0_root();
    test_short_coarse_pages();
    test_walk_outputs_clear_on_failure();
    test_short_rejected_mapping_clears_outputs();
    test_lpae_walk();
    test_lpae_selected_truncated_root();
    test_lpae_split_boundary_blocks();
    return 0;
}
