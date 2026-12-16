/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef KP_ARM_MMU_H
#define KP_ARM_MMU_H

#include <stdint.h>

enum arm32_translation_format {
    ARM32_TRANSLATION_SHORT_DESC = 0,
    ARM32_TRANSLATION_LPAE = 1,
};

struct arm32_mmu_state {
    uint64_t ttbr0;
    uint64_t ttbr1;
    uint32_t ttbcr;
    uint32_t sctlr;
    uint32_t dacr;
    uint8_t n;
    uint8_t format;
};

/*
 * Resolve a child page-table mapping with explicit bounds and alignment.
 * The callback must return zero only when the complete range is mapped.
 */
typedef int (*arm32_phys_to_virt_fn)(uint64_t pa, uint32_t size,
                                     uint32_t alignment, uintptr_t *va,
                                     void *opaque);

struct arm32_mmu_root {
    uint64_t pa;
    uint32_t table_size;
    uint32_t alignment;
    uint32_t va_base;
    uint64_t va_start;
    uint64_t va_end; /* exclusive; 2^32 represents the end of the AArch32 VA space */
    uint8_t format;
    uint8_t from_ttbr1;
    uint8_t start_level;
    uint8_t txsz;
};

int arm32_read_mmu_state(struct arm32_mmu_state *state);
int arm32_mmu_is_enabled(const struct arm32_mmu_state *state);

/*
 * Select the active root for a 32-bit VA. LPAE root metadata includes the
 * architecture-defined table size/alignment and the relative VA base needed
 * for truncated TTBR1 tables. Return -2 for an address in an uncovered gap.
 */
int arm32_select_mmu_root(const struct arm32_mmu_state *state,
                          uint32_t va, struct arm32_mmu_root *root);
int arm32_short_desc_translate_selected(const struct arm32_mmu_root *root,
                                        uintptr_t root_va, uint32_t va,
                                        arm32_phys_to_virt_fn phys_to_virt,
                                        void *opaque, uint64_t *pa,
                                        uint32_t *leaf_desc);
int arm32_lpae_translate_selected(const struct arm32_mmu_root *root,
                                  uintptr_t root_va, uint32_t va,
                                  arm32_phys_to_virt_fn phys_to_virt,
                                  void *opaque, uint64_t *pa,
                                  uint64_t *leaf_desc);

#endif
