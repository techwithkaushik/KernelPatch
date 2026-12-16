/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "pgtable.h"
#include "mmu.h"

/*
 * Read-only ARMv7 stage-1 page-table walker.
 *
 * root_va is the already-mapped virtual address of the TTBR root table.
 * child table descriptors contain physical addresses, translated through
 * the caller supplied phys_to_virt callback. This keeps address-space policy
 * outside the descriptor walker and avoids assuming PA == kernel VA.
 */
enum {
    ARM32_PGTABLE_OK = 0,
    ARM32_PGTABLE_INVALID = -1,
    ARM32_PGTABLE_UNMAPPED = -2,
    ARM32_PGTABLE_UNSUPPORTED = -3,
};

static int arm32_resolve_child(arm32_phys_to_virt_fn resolve,
                               uint64_t pa, uint32_t size,
                               uint32_t alignment, void *opaque,
                               uintptr_t *child_va)
{
    uintptr_t va;

    if (!resolve || !child_va || size == 0u || alignment == 0u ||
        (alignment & (alignment - 1u)) != 0u)
        return ARM32_PGTABLE_INVALID;

    va = 0;
    if (resolve(pa, size, alignment, &va, opaque) != 0 || va == 0u ||
        (va & ((uintptr_t)alignment - 1u)) != 0u ||
        va > (~(uintptr_t)0) - (uintptr_t)size)
        return ARM32_PGTABLE_INVALID;

    *child_va = va;
    return ARM32_PGTABLE_OK;
}

static int arm32_mapping_within_root(const struct arm32_mmu_root *root,
                                     uint32_t va, uint32_t shift)
{
    uint64_t size = 1ull << shift;
    uint64_t start = (uint64_t)va & ~(size - 1ull);
    uint64_t end = start + size;

    return root && start >= root->va_start && end <= root->va_end;
}

static inline uint64_t arm32_short_supersection_pa(uint32_t desc)
{
    /* ARMv7 supersection extension bits [23:20] encode PA[39:36]. */
    return ((uint64_t)(desc & 0x00f00000u) << 16) |
           (uint64_t)(desc & ARM32_SD_L1_SUPER_ADDR_MASK);
}

static int arm32_short_desc_translate_entries(uintptr_t root_va, uint32_t va,
                                              uint32_t root_entries,
                                              arm32_phys_to_virt_fn phys_to_virt,
                                              void *opaque, uint64_t *pa,
                                              uint32_t *leaf_desc,
                                              uint32_t *mapping_shift)
{
    if (pa) *pa = 0;
    if (leaf_desc) *leaf_desc = 0;
    if (mapping_shift) *mapping_shift = 0;
    if (!root_va || !phys_to_virt || !pa ||
        root_entries == 0u || root_entries > 4096u ||
        (root_entries & (root_entries - 1u)) != 0u)
        return ARM32_PGTABLE_INVALID;

    uint32_t index = arm32_sd_l1_index(va) & (root_entries - 1u);
    const volatile uint32_t *l1 = (const volatile uint32_t *)root_va;
    uint32_t d1 = l1[index];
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
        if (mapping_shift) *mapping_shift = shift;
        return ARM32_PGTABLE_OK;
    }

    if (type1 != ARM32_SD_L1_COARSE)
        return ARM32_PGTABLE_UNMAPPED;

    uintptr_t l2_va;
    if (arm32_resolve_child(phys_to_virt,
            d1 & ARM32_SD_L1_COARSE_ADDR_MASK, 1024u, 1024u,
            opaque, &l2_va) != ARM32_PGTABLE_OK)
        return ARM32_PGTABLE_INVALID;

    const volatile uint32_t *l2 = (const volatile uint32_t *)l2_va;
    uint32_t d2 = l2[arm32_sd_l2_index(va)];
    uint32_t type2 = d2 & ARM32_SD_L2_TYPE_MASK;

    if (type2 == ARM32_SD_L2_LARGE) {
        if (mapping_shift) *mapping_shift = ARM32_SHORT_LARGE_SHIFT;
        *pa = (uint64_t)(d2 & ARM32_SD_L2_LARGE_ADDR_MASK) |
              ((uint64_t)va & (ARM32_SHORT_LARGE_SIZE - 1));
    } else if (type2 == ARM32_SD_L2_SMALL || type2 == ARM32_SD_L2_SMALL_XN) {
        if (mapping_shift) *mapping_shift = ARM32_PAGE_SHIFT;
        *pa = (uint64_t)(d2 & ARM32_SD_L2_SMALL_ADDR_MASK) |
              ((uint64_t)va & (ARM32_PAGE_SIZE - 1));
    } else {
        return ARM32_PGTABLE_UNMAPPED;
    }

    if (leaf_desc) *leaf_desc = d2;
    return ARM32_PGTABLE_OK;
}

int arm32_short_desc_translate(uintptr_t root_va, uint32_t va,
                               arm32_phys_to_virt_fn phys_to_virt,
                               void *opaque, uint64_t *pa,
                               uint32_t *leaf_desc)
{
    return arm32_short_desc_translate_entries(root_va, va, 4096u,
                                              phys_to_virt, opaque, pa,
                                              leaf_desc, 0);
}

int arm32_short_desc_translate_selected(const struct arm32_mmu_root *root,
                                        uintptr_t root_va, uint32_t va,
                                        arm32_phys_to_virt_fn phys_to_virt,
                                        void *opaque, uint64_t *pa,
                                        uint32_t *leaf_desc)
{
    if (pa) *pa = 0;
    if (leaf_desc) *leaf_desc = 0;
    if (!root || !pa || root->format != ARM32_TRANSLATION_SHORT_DESC ||
        root->start_level != 1u || root->table_size < 4u ||
        (root->table_size & 3u) != 0u || root->alignment == 0u ||
        (root->alignment & (root->alignment - 1u)) != 0u ||
        ((uintptr_t)root_va & ((uintptr_t)root->alignment - 1u)) != 0u ||
        root->txsz > 7u)
        return ARM32_PGTABLE_INVALID;

    if (root->table_size != root->alignment ||
        root->va_start >= root->va_end ||
        (uint64_t)va < root->va_start || (uint64_t)va >= root->va_end)
        return ARM32_PGTABLE_INVALID;
    if (root->from_ttbr1) {
        if (root->txsz != 0u &&
            (va >> (32u - root->txsz)) == 0u)
            return ARM32_PGTABLE_INVALID;
        if (root->table_size != 16384u)
            return ARM32_PGTABLE_INVALID;
    } else if (root->txsz != 0u &&
               (va >> (32u - root->txsz)) != 0u) {
        return ARM32_PGTABLE_INVALID;
    }

    {
        uint32_t leaf = 0u;
        uint32_t shift = 0u;
        int rc = arm32_short_desc_translate_entries(root_va, va,
                    root->table_size / 4u, phys_to_virt, opaque, pa,
                    &leaf, &shift);
        if (rc == ARM32_PGTABLE_OK &&
            !arm32_mapping_within_root(root, va, shift)) {
            /* Do not leak a translation for a mapping crossing this root. */
            *pa = 0;
            leaf = 0;
            return ARM32_PGTABLE_INVALID;
        }
        if (leaf_desc)
            *leaf_desc = leaf;
        return rc;
    }
}

int arm32_lpae_translate_selected(const struct arm32_mmu_root *root,
                                   uintptr_t root_va, uint32_t va,
                                   arm32_phys_to_virt_fn phys_to_virt,
                                   void *opaque, uint64_t *pa,
                                   uint64_t *leaf_desc)
{
    uint32_t relative_va;
    unsigned int level;
    uint32_t entries;
    int root_at_level2;
    const volatile uint64_t *table;
    uint64_t desc;

    if (pa) *pa = 0;
    if (leaf_desc) *leaf_desc = 0;
    if (!root || !root_va || !phys_to_virt || !pa ||
        root->format != ARM32_TRANSLATION_LPAE ||
        root->va_start >= root->va_end ||
        (uint64_t)va < root->va_start || (uint64_t)va >= root->va_end ||
        (root->start_level != 1u && root->start_level != 2u) ||
        root->table_size < 8u || root->table_size > 4096u ||
        (root->table_size & 7u) != 0u ||
        root->table_size != root->alignment || root->txsz > 7u ||
        root->start_level != (root->txsz >= 2u ? 2u : 1u) ||
        root->alignment == 0u ||
        (root->alignment & (root->alignment - 1u)) != 0u ||
        ((uintptr_t)root_va & ((uintptr_t)root->alignment - 1u)) != 0u)
        return ARM32_PGTABLE_INVALID;

    if ((uint64_t)va < (uint64_t)root->va_base)
        return ARM32_PGTABLE_INVALID;
    relative_va = va - root->va_base;
    entries = root->table_size / 8u;
    table = (const volatile uint64_t *)root_va;
    level = root->start_level;
    root_at_level2 = level == 2u;

    if (level == 1u) {
        uint32_t index = (relative_va >> ARM32_LPAE_L1_SHIFT) & 3u;
        if (index >= entries)
            return ARM32_PGTABLE_INVALID;
        desc = table[index];
        if (!arm32_lpae_desc_valid(desc))
            return ARM32_PGTABLE_UNMAPPED;
        if (arm32_lpae_desc_is_block(desc, 1u)) {
            if (!arm32_mapping_within_root(root, va, ARM32_LPAE_L1_SHIFT))
                return ARM32_PGTABLE_INVALID;
            *pa = (desc & ARM32_LPAE_L1_BLOCK_MASK) |
                  ((uint64_t)va & ((1ull << ARM32_LPAE_L1_SHIFT) - 1ull));
            if (leaf_desc) *leaf_desc = desc;
            return ARM32_PGTABLE_OK;
        }
        if (!arm32_lpae_desc_is_table(desc, 1u))
            return ARM32_PGTABLE_UNSUPPORTED;
        {
            uintptr_t child_va;
            if (arm32_resolve_child(phys_to_virt,
                    arm32_lpae_table_pa(desc), ARM32_PAGE_SIZE,
                    ARM32_PAGE_SIZE, opaque, &child_va) != ARM32_PGTABLE_OK)
                return ARM32_PGTABLE_INVALID;
            table = (const volatile uint64_t *)child_va;
        }
        level = 2u;
    }

    if (level == 2u) {
        uint32_t index = ((root_at_level2 ? relative_va : va) >>
                          ARM32_LPAE_L2_SHIFT) & ARM32_LPAE_INDEX_MASK;
        if (root_at_level2 && index >= entries)
            return ARM32_PGTABLE_INVALID;
        desc = table[index];
        if (!arm32_lpae_desc_valid(desc))
            return ARM32_PGTABLE_UNMAPPED;
        if (arm32_lpae_desc_is_block(desc, 2u)) {
            if (!arm32_mapping_within_root(root, va, ARM32_LPAE_L2_SHIFT))
                return ARM32_PGTABLE_INVALID;
            *pa = (desc & ARM32_LPAE_L2_BLOCK_MASK) |
                  ((uint64_t)va & ((1ull << ARM32_LPAE_L2_SHIFT) - 1ull));
            if (leaf_desc) *leaf_desc = desc;
            return ARM32_PGTABLE_OK;
        }
        if (!arm32_lpae_desc_is_table(desc, 2u))
            return ARM32_PGTABLE_UNSUPPORTED;
        {
            uintptr_t child_va;
            if (arm32_resolve_child(phys_to_virt,
                    arm32_lpae_table_pa(desc), ARM32_PAGE_SIZE,
                    ARM32_PAGE_SIZE, opaque, &child_va) != ARM32_PGTABLE_OK)
                return ARM32_PGTABLE_INVALID;
            table = (const volatile uint64_t *)child_va;
        }
    }

    desc = table[arm32_lpae_l3_index(va)];
    if (!arm32_lpae_desc_is_page(desc, 3u))
        return ARM32_PGTABLE_UNMAPPED;
    if (!arm32_mapping_within_root(root, va, ARM32_PAGE_SHIFT))
        return ARM32_PGTABLE_INVALID;
    *pa = (desc & ARM32_LPAE_L3_PAGE_MASK) |
          ((uint64_t)va & (ARM32_PAGE_SIZE - 1u));
    if (leaf_desc) *leaf_desc = desc;
    return ARM32_PGTABLE_OK;
}

/* Compatibility wrapper for a complete four-entry L1 root. */
int arm32_lpae_translate(uintptr_t root_va, uint32_t va,
                         arm32_phys_to_virt_fn phys_to_virt,
                         void *opaque, uint64_t *pa,
                         uint64_t *leaf_desc)
{
    const struct arm32_mmu_root root = {
        .pa = 0,
        .table_size = 32u,
        .alignment = 32u,
        .va_base = 0u,
        .va_start = 0u,
        .va_end = 1ull << 32,
        .format = ARM32_TRANSLATION_LPAE,
        .from_ttbr1 = 0u,
        .start_level = 1u,
        .txsz = 0u,
    };
    return arm32_lpae_translate_selected(&root, root_va, va, phys_to_virt,
                                         opaque, pa, leaf_desc);
}
