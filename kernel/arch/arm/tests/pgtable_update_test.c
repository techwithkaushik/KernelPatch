/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <assert.h>
#include <stdint.h>
#include "pgtable.h"

static void test_short_descriptors(void)
{
    uint32_t d = 0;
    assert(arm32_sd_make_section_desc(0x81200000ull, 0x00000c00u, &d) == 0);
    assert(d == (0x81200000u | 0x00000c00u | ARM32_SD_L1_SECTION));
    d = 0xdeadbeefu;
    assert(arm32_sd_make_section_desc(0x81201000ull, 0, &d) == -1);
    assert(d == 0u);
    assert(arm32_sd_make_section_desc(0x100000000ull, 0, &d) == -1);
    assert(arm32_sd_make_section_desc(0x81200000ull,
           ARM32_SD_L1_SECTION_SUPER, &d) == -1);

    assert(arm32_sd_make_coarse_desc(0x12345400ull, 0x20u, &d) == 0);
    assert(d == (0x12345400u | 0x20u | ARM32_SD_L1_COARSE));
    d = 0xdeadbeefu;
    assert(arm32_sd_make_coarse_desc(0x12345401ull, 0, &d) == -1);
    assert(d == 0u);

    assert(arm32_sd_make_large_page_desc(0x34560000ull, 0x45cu, &d) == 0);
    assert(d == (0x34560000u | 0x45cu | ARM32_SD_L2_LARGE));
    assert(arm32_sd_make_large_page_desc(0x34561000ull, 0, &d) == -1);
    assert(arm32_sd_make_large_page_desc(0x100000000ull, 0, &d) == -1);
    assert(arm32_sd_make_large_page_desc(0x34560000ull,
           ARM32_SD_L2_LARGE_ADDR_MASK, &d) == -1);
    assert(arm32_sd_make_large_page_desc(0x34560000ull,
           ARM32_SD_L2_TYPE_MASK, &d) == -1);

    assert(arm32_sd_make_small_page_desc(0x23456000ull, 0x45cu, 1, &d) == 0);
    assert(d == (0x23456000u | 0x45cu | ARM32_SD_L2_SMALL_XN));
    assert(arm32_sd_make_small_page_desc(0x23456000ull, 0, 0, &d) == 0);
    assert((d & ARM32_SD_L2_TYPE_MASK) == ARM32_SD_L2_SMALL);
    assert(arm32_sd_make_small_page_desc(0x23456001ull, 0, 0, &d) == -1);
}

static void test_lpae_descriptors(void)
{
    uint64_t d = 0;
    assert(arm32_lpae_make_table_desc(0x12f001000ull, 0x100ull, &d) == 0);
    assert(d == (0x12f001000ull | 0x100ull | ARM32_LPAE_DESC_TABLE));
    assert(arm32_lpae_table_pa(d) == 0x12f001000ull);
    d = 0xdeadbeefdeadbeefull;
    assert(arm32_lpae_make_table_desc(0x12f001001ull, 0, &d) == -1);
    assert(d == 0ull);
    assert(arm32_lpae_make_table_desc(1ull << 40, 0, &d) == -1);

    assert(arm32_lpae_make_block_desc(0x80000000ull, 1, 0x400ull, &d) == 0);
    assert(d == (0x80000000ull | 0x400ull | ARM32_LPAE_DESC_BLOCK));
    d = 0xdeadbeefdeadbeefull;
    assert(arm32_lpae_make_block_desc(0x80001000ull, 1, 0, &d) == -1);
    assert(d == 0ull);
    assert(arm32_lpae_make_block_desc(0x80000000ull, 1, 0x1000ull, &d) == -1);
    assert(arm32_lpae_make_block_desc(0x80200000ull, 2, 0, &d) == 0);
    assert(arm32_lpae_make_block_desc(0x80201000ull, 2, 0, &d) == -1);
    assert(arm32_lpae_make_block_desc(0x80200000ull, 2, 0x1000ull, &d) == -1);
    assert(arm32_lpae_make_block_desc(0x80000000ull, 3, 0, &d) == -1);

    assert(arm32_lpae_make_page_desc(0x12f123000ull, 0x740ull, &d) == 0);
    assert(d == (0x12f123000ull | 0x740ull | ARM32_LPAE_DESC_PAGE));
    d = 0xdeadbeefdeadbeefull;
    assert(arm32_lpae_make_page_desc(0x12f123001ull, 0, &d) == -1);
    assert(d == 0ull);
    assert(arm32_lpae_make_page_desc(1ull << 40, 0, &d) == -1);
}

int main(void)
{
    test_short_descriptors();
    test_lpae_descriptors();
    return 0;
}
