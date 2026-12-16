/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef KP_ARM_PGTABLE_MEMORY_H
#define KP_ARM_PGTABLE_MEMORY_H

#include <stdint.h>
#include "mmu.h"

/*
 * Resolve a physical page-table range through an explicitly supplied mapping
 * callback. This helper never treats a physical address as a C pointer and
 * never allocates, modifies, or publishes page-table entries.
 */
typedef void *(*arm32_table_map_fn)(uint64_t pa, uint32_t length,
                                     void *context);

int arm32_resolve_table_memory(uint64_t table_pa, uint32_t table_size,
                               uint32_t alignment,
                               arm32_table_map_fn phys_to_virt,
                               void *context, void **table_va);

/*
 * Calculate an entry address inside an already-resolved table. Supports
 * 32-bit short-descriptor and 64-bit LPAE entries; does not dereference it.
 */
int arm32_table_entry_address(void *table_va, uint32_t table_size,
                              uint32_t index, uint32_t entry_size,
                              void **entry_va);


/* Adapter context for the bounds-aware page-table walker callback. */
struct arm32_table_resolver_context {
    arm32_table_map_fn map;
    void *context;
};

int arm32_table_resolve_for_walk(uint64_t pa, uint32_t size,
                                 uint32_t alignment, uintptr_t *va,
                                 void *opaque);

#endif
