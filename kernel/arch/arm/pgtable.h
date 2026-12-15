/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef KP_ARM_PGTABLE_FORMAT_H
#define KP_ARM_PGTABLE_FORMAT_H

#include <stdint.h>

/*
 * ARMv7 stage-1 translation descriptor definitions.
 *
 * This header deliberately describes both supported hardware formats but
 * does not select a format or install translation tables. Runtime selection
 * must come from the active kernel's TTBCR.EAE state, not from pointer width.
 */
#define ARM32_PAGE_SHIFT              12u
#define ARM32_PAGE_SIZE               (1u << ARM32_PAGE_SHIFT)
#define ARM32_SHORT_L1_SHIFT          20u
#define ARM32_SHORT_SECTION_SIZE      (1u << ARM32_SHORT_L1_SHIFT)
#define ARM32_SHORT_L2_SHIFT          12u
#define ARM32_SHORT_LARGE_SHIFT       16u
#define ARM32_SHORT_LARGE_SIZE        (1u << ARM32_SHORT_LARGE_SHIFT)
#define ARM32_SHORT_SUPER_SHIFT       24u
#define ARM32_SHORT_SUPER_SIZE        (1u << ARM32_SHORT_SUPER_SHIFT)

/* Short-descriptor first-level entry types (TTBCR.EAE == 0). */
#define ARM32_SD_L1_TYPE_MASK         0x3u
#define ARM32_SD_L1_FAULT             0x0u
#define ARM32_SD_L1_COARSE            0x1u
#define ARM32_SD_L1_SECTION           0x2u
#define ARM32_SD_L1_FINE              0x3u /* deprecated; not supported */
#define ARM32_SD_L1_SECTION_SUPER     (1u << 18)
#define ARM32_SD_L1_COARSE_ADDR_MASK  0xfffffc00u
#define ARM32_SD_L1_SECTION_ADDR_MASK 0xfff00000u
#define ARM32_SD_L1_SUPER_ADDR_MASK   0xff000000u

/* Short-descriptor second-level entry types. */
#define ARM32_SD_L2_TYPE_MASK         0x3u
#define ARM32_SD_L2_LARGE             0x1u
#define ARM32_SD_L2_SMALL             0x2u
#define ARM32_SD_L2_SMALL_XN          0x3u
#define ARM32_SD_L2_LARGE_ADDR_MASK   0xffff0000u
#define ARM32_SD_L2_SMALL_ADDR_MASK   0xfffff000u

static inline unsigned int arm32_sd_l1_index(uint32_t va)
{
    return va >> ARM32_SHORT_L1_SHIFT;
}

static inline unsigned int arm32_sd_l2_index(uint32_t va)
{
    return (va >> ARM32_SHORT_L2_SHIFT) & 0xffu;
}

static inline int arm32_sd_l1_is_section(uint32_t desc)
{
    return (desc & ARM32_SD_L1_TYPE_MASK) == ARM32_SD_L1_SECTION;
}

static inline int arm32_sd_l1_is_coarse(uint32_t desc)
{
    return (desc & ARM32_SD_L1_TYPE_MASK) == ARM32_SD_L1_COARSE;
}

/* Long-descriptor format (TTBCR.EAE == 1), 4 KiB granule, up to 40-bit PA. */
#define ARM32_LPAE_DESC_VALID         (1ull << 0)
#define ARM32_LPAE_DESC_TABLE_PAGE    (1ull << 1)
#define ARM32_LPAE_DESC_TYPE_MASK     0x3ull
#define ARM32_LPAE_DESC_BLOCK         0x1ull
#define ARM32_LPAE_DESC_TABLE         0x3ull
#define ARM32_LPAE_DESC_PAGE          0x3ull
#define ARM32_LPAE_PA_MASK            0x000000fffffff000ull
#define ARM32_LPAE_L1_BLOCK_MASK      0x000000ffc0000000ull
#define ARM32_LPAE_L2_BLOCK_MASK      0x000000ffffe00000ull
#define ARM32_LPAE_L3_PAGE_MASK       0x000000fffffff000ull

#define ARM32_LPAE_L1_SHIFT           30u
#define ARM32_LPAE_L2_SHIFT           21u
#define ARM32_LPAE_L3_SHIFT           12u
#define ARM32_LPAE_INDEX_MASK         0x1ffu

static inline unsigned int arm32_lpae_l1_index(uint32_t va)
{
    return (va >> ARM32_LPAE_L1_SHIFT) & 0x3u;
}

static inline unsigned int arm32_lpae_l2_index(uint32_t va)
{
    return (va >> ARM32_LPAE_L2_SHIFT) & ARM32_LPAE_INDEX_MASK;
}

static inline unsigned int arm32_lpae_l3_index(uint32_t va)
{
    return (va >> ARM32_LPAE_L3_SHIFT) & ARM32_LPAE_INDEX_MASK;
}

static inline int arm32_lpae_desc_valid(uint64_t desc)
{
    return (desc & ARM32_LPAE_DESC_VALID) != 0;
}

static inline int arm32_lpae_desc_is_table(uint64_t desc, unsigned int level)
{
    if (!arm32_lpae_desc_valid(desc) || level >= 3)
        return 0;
    return (desc & ARM32_LPAE_DESC_TYPE_MASK) == ARM32_LPAE_DESC_TABLE;
}

static inline int arm32_lpae_desc_is_block(uint64_t desc, unsigned int level)
{
    if (!arm32_lpae_desc_valid(desc) || level == 0 || level >= 3)
        return 0;
    return (desc & ARM32_LPAE_DESC_TYPE_MASK) == ARM32_LPAE_DESC_BLOCK;
}

static inline int arm32_lpae_desc_is_page(uint64_t desc, unsigned int level)
{
    return level == 3 && arm32_lpae_desc_valid(desc) &&
           (desc & ARM32_LPAE_DESC_TYPE_MASK) == ARM32_LPAE_DESC_PAGE;
}

static inline uint64_t arm32_lpae_table_pa(uint64_t desc)
{
    return desc & ARM32_LPAE_PA_MASK;
}

/*
 * Descriptor constructors for the future ARM32 page-table update engine.
 * They only encode descriptors; callers remain responsible for table
 * allocation, access permissions, atomic publication, cache maintenance,
 * and TLB invalidation.
 */
int arm32_sd_make_section_desc(uint64_t pa, uint32_t attrs, uint32_t *desc);
int arm32_sd_make_coarse_desc(uint64_t table_pa, uint32_t attrs, uint32_t *desc);
int arm32_sd_make_large_page_desc(uint64_t pa, uint32_t attrs, uint32_t *desc);
int arm32_sd_make_small_page_desc(uint64_t pa, uint32_t attrs, int execute_never,
                                  uint32_t *desc);
int arm32_lpae_make_table_desc(uint64_t table_pa, uint64_t attrs, uint64_t *desc);
int arm32_lpae_make_block_desc(uint64_t pa, unsigned int level,
                               uint64_t attrs, uint64_t *desc);
int arm32_lpae_make_page_desc(uint64_t pa, uint64_t attrs, uint64_t *desc);

#endif
