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

struct arm32_mmu_root {
    uint64_t pa;
    uint8_t format;
    uint8_t from_ttbr1;
};

/* Privileged ARMv7-A register snapshot. Must run in the kernel's current
 * translation regime; it does not change TTBCR, TTBRs, DACR or SCTLR. */
int arm32_read_mmu_state(struct arm32_mmu_state *state);

/* Returns nonzero only when SCTLR.M says stage-1 translation is enabled. */
int arm32_mmu_is_enabled(const struct arm32_mmu_state *state);

/* Select the active root for a 32-bit VA and return its physical base.
 * The caller must map this PA before passing its VA to pgtable_walk.c. */
int arm32_select_mmu_root(const struct arm32_mmu_state *state,
                          uint32_t va, struct arm32_mmu_root *root);

#endif
