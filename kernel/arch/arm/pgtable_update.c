/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "pgtable.h"

#define ARM32_U32_MAX 0xffffffffull
#define ARM32_LPAE_PA_LIMIT (1ull << 40)

int arm32_sd_make_section_desc(uint64_t pa, uint32_t attrs, uint32_t *desc)
{
    if (desc) *desc = 0;
    if (!desc || pa > ARM32_U32_MAX ||
        (pa & (ARM32_SHORT_SECTION_SIZE - 1u)) != 0u ||
        (attrs & (ARM32_SD_L1_SECTION_ADDR_MASK |
                  ARM32_SD_L1_TYPE_MASK |
                  ARM32_SD_L1_SECTION_SUPER)) != 0u)
        return -1;
    *desc = (uint32_t)pa | attrs | ARM32_SD_L1_SECTION;
    return 0;
}

int arm32_sd_make_coarse_desc(uint64_t table_pa, uint32_t attrs, uint32_t *desc)
{
    if (desc) *desc = 0;
    if (!desc || table_pa > ARM32_U32_MAX ||
        (table_pa & 0x3ffu) != 0u ||
        (attrs & (ARM32_SD_L1_COARSE_ADDR_MASK |
                  ARM32_SD_L1_TYPE_MASK)) != 0u)
        return -1;
    *desc = (uint32_t)table_pa | attrs | ARM32_SD_L1_COARSE;
    return 0;
}

int arm32_sd_make_large_page_desc(uint64_t pa, uint32_t attrs, uint32_t *desc)
{
    if (desc) *desc = 0;
    if (!desc || pa > ARM32_U32_MAX ||
        (pa & (ARM32_SHORT_LARGE_SIZE - 1u)) != 0u ||
        (attrs & (ARM32_SD_L2_LARGE_ADDR_MASK |
                  ARM32_SD_L2_TYPE_MASK)) != 0u)
        return -1;
    *desc = (uint32_t)pa | attrs | ARM32_SD_L2_LARGE;
    return 0;
}

int arm32_sd_make_small_page_desc(uint64_t pa, uint32_t attrs,
                                  int execute_never, uint32_t *desc)
{
    if (desc) *desc = 0;
    if (!desc || pa > ARM32_U32_MAX ||
        (pa & (ARM32_PAGE_SIZE - 1u)) != 0u ||
        (attrs & (ARM32_SD_L2_SMALL_ADDR_MASK |
                  ARM32_SD_L2_TYPE_MASK)) != 0u)
        return -1;
    *desc = (uint32_t)pa | attrs |
            (execute_never ? ARM32_SD_L2_SMALL_XN : ARM32_SD_L2_SMALL);
    return 0;
}

int arm32_lpae_make_table_desc(uint64_t table_pa, uint64_t attrs, uint64_t *desc)
{
    if (desc) *desc = 0;
    if (!desc || table_pa >= ARM32_LPAE_PA_LIMIT ||
        (table_pa & (ARM32_PAGE_SIZE - 1u)) != 0u ||
        (attrs & (ARM32_LPAE_PA_MASK | ARM32_LPAE_DESC_TYPE_MASK)) != 0u)
        return -1;
    *desc = table_pa | attrs | ARM32_LPAE_DESC_TABLE;
    return 0;
}

int arm32_lpae_make_block_desc(uint64_t pa, unsigned int level,
                               uint64_t attrs, uint64_t *desc)
{
    if (desc) *desc = 0;
    uint64_t shift;

    if (level == 1u) {
        shift = ARM32_LPAE_L1_SHIFT;
    } else if (level == 2u) {
        shift = ARM32_LPAE_L2_SHIFT;
    } else {
        return -1;
    }

    if (!desc || pa >= ARM32_LPAE_PA_LIMIT ||
        (pa & ((1ull << shift) - 1ull)) != 0ull ||
        (attrs & (ARM32_LPAE_PA_MASK | ARM32_LPAE_DESC_TYPE_MASK)) != 0ull)
        return -1;

    *desc = pa | attrs | ARM32_LPAE_DESC_BLOCK;
    return 0;
}

int arm32_lpae_make_page_desc(uint64_t pa, uint64_t attrs, uint64_t *desc)
{
    if (desc) *desc = 0;
    if (!desc || pa >= ARM32_LPAE_PA_LIMIT ||
        (pa & (ARM32_PAGE_SIZE - 1u)) != 0u ||
        (attrs & (ARM32_LPAE_L3_PAGE_MASK |
                  ARM32_LPAE_DESC_TYPE_MASK)) != 0u)
        return -1;
    *desc = pa | attrs | ARM32_LPAE_DESC_PAGE;
    return 0;
}
