/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "pgtable.h"

/*
 * Read-only ARMv7 stage-1 page-table walker.
 *
 * root_va is the already-mapped virtual address of the TTBR root table.
 * child table descriptors contain physical addresses, translated through
 * the caller supplied phys_to_virt callback. This keeps address-space policy
 * outside the descriptor walker and avoids assuming PA == kernel VA.
 */
typedef uintptr_t (*arm32_phys_to_virt_fn)(uint64_t pa, void *opaque);

enum {
    ARM32_PGTABLE_OK = 0,
    ARM32_PGTABLE_INVALID = -1,
    ARM32_PGTABLE_UNMAPPED = -2,
    ARM32_PGTABLE_UNSUPPORTED = -3,
};

static inline uint64_t arm32_short_supersection_pa(uint32_t desc)
{
    /* ARMv7 supersection extension bits [23:20] encode PA[39:36]. */
    return ((uint64_t)(desc & 0x00f00000u) << 16) |
           (uint64_t)(desc & ARM32_SD_L1_SUPER_ADDR_MASK);
}

int arm32_short_desc_translate(uintptr_t root_va, uint32_t va,
                               arm32_phys_to_virt_fn phys_to_virt,
                               void *opaque, uint64_t *pa,
                               uint32_t *leaf_desc)
{
    if (!root_va || !phys_to_virt || !pa)
        return ARM32_PGTABLE_INVALID;

    const volatile uint32_t *l1 = (const volatile uint32_t *)root_va;
    uint32_t d1 = l1[arm32_sd_l1_index(va)];
    uint32_t type1 = d1 & ARM32_SD_L1_TYPE_MASK;

    if (type1 == ARM32_SD_L1_SECTION) {
        uint64_t base;
        unsigned int shift;
        if (d1 & ARM32_SD_L1_SECTION_SUPER) {
            base = arm32_short_supersection_pa(d1);
            shift = ARM32_SHORT_SUPER_SHIFT;
        } else {
            base = d1 & ARM32_SD_L1_SECTION_ADDR_MASK;
            shift = ARM32_SHORT_L1_SHIFT;
        }
        *pa = base | ((uint64_t)va & ((1ull << shift) - 1));
        if (leaf_desc) *leaf_desc = d1;
        return ARM32_PGTABLE_OK;
    }

    if (type1 != ARM32_SD_L1_COARSE)
        return ARM32_PGTABLE_UNMAPPED;

    uintptr_t l2_va = phys_to_virt(d1 & ARM32_SD_L1_COARSE_ADDR_MASK, opaque);
    if (!l2_va)
        return ARM32_PGTABLE_INVALID;

    const volatile uint32_t *l2 = (const volatile uint32_t *)l2_va;
    uint32_t d2 = l2[arm32_sd_l2_index(va)];
    uint32_t type2 = d2 & ARM32_SD_L2_TYPE_MASK;

    if (type2 == ARM32_SD_L2_LARGE) {
        *pa = (uint64_t)(d2 & ARM32_SD_L2_LARGE_ADDR_MASK) |
              ((uint64_t)va & (ARM32_SHORT_LARGE_SIZE - 1));
    } else if (type2 == ARM32_SD_L2_SMALL || type2 == ARM32_SD_L2_SMALL_XN) {
        *pa = (uint64_t)(d2 & ARM32_SD_L2_SMALL_ADDR_MASK) |
              ((uint64_t)va & (ARM32_PAGE_SIZE - 1));
    } else {
        return ARM32_PGTABLE_UNMAPPED;
    }

    if (leaf_desc) *leaf_desc = d2;
    return ARM32_PGTABLE_OK;
}

int arm32_lpae_translate(uintptr_t root_va, uint32_t va,
                         arm32_phys_to_virt_fn phys_to_virt,
                         void *opaque, uint64_t *pa,
                         uint64_t *leaf_desc)
{
    if (!root_va || !phys_to_virt || !pa)
        return ARM32_PGTABLE_INVALID;

    const volatile uint64_t *l1 = (const volatile uint64_t *)root_va;
    uint64_t d1 = l1[arm32_lpae_l1_index(va)];

    if (!arm32_lpae_desc_valid(d1))
        return ARM32_PGTABLE_UNMAPPED;

    if (arm32_lpae_desc_is_block(d1, 1)) {
        *pa = (d1 & ARM32_LPAE_L1_BLOCK_MASK) |
              ((uint64_t)va & ((1ull << ARM32_LPAE_L1_SHIFT) - 1));
        if (leaf_desc) *leaf_desc = d1;
        return ARM32_PGTABLE_OK;
    }
    if (!arm32_lpae_desc_is_table(d1, 1))
        return ARM32_PGTABLE_UNSUPPORTED;

    uintptr_t l2_va = phys_to_virt(arm32_lpae_table_pa(d1), opaque);
    if (!l2_va) return ARM32_PGTABLE_INVALID;
    const volatile uint64_t *l2 = (const volatile uint64_t *)l2_va;
    uint64_t d2 = l2[arm32_lpae_l2_index(va)];

    if (!arm32_lpae_desc_valid(d2))
        return ARM32_PGTABLE_UNMAPPED;
    if (arm32_lpae_desc_is_block(d2, 2)) {
        *pa = (d2 & ARM32_LPAE_L2_BLOCK_MASK) |
              ((uint64_t)va & ((1ull << ARM32_LPAE_L2_SHIFT) - 1));
        if (leaf_desc) *leaf_desc = d2;
        return ARM32_PGTABLE_OK;
    }
    if (!arm32_lpae_desc_is_table(d2, 2))
        return ARM32_PGTABLE_UNSUPPORTED;

    uintptr_t l3_va = phys_to_virt(arm32_lpae_table_pa(d2), opaque);
    if (!l3_va) return ARM32_PGTABLE_INVALID;
    const volatile uint64_t *l3 = (const volatile uint64_t *)l3_va;
    uint64_t d3 = l3[arm32_lpae_l3_index(va)];

    if (!arm32_lpae_desc_is_page(d3, 3))
        return ARM32_PGTABLE_UNMAPPED;

    *pa = (d3 & ARM32_LPAE_L3_PAGE_MASK) |
          ((uint64_t)va & (ARM32_PAGE_SIZE - 1));
    if (leaf_desc) *leaf_desc = d3;
    return ARM32_PGTABLE_OK;
}
