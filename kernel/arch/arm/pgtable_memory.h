/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef KP_ARM_PGTABLE_MEMORY_H
#define KP_ARM_PGTABLE_MEMORY_H

#include <stdint.h>

/*
 * Resolve a physical page-table range through an explicitly supplied mapping
 * callback. This helper never treats a physical address as a C pointer and
 * never allocates, modifies, or publishes page-table entries.
 */
typedef void *(*arm32_phys_to_virt_fn)(uint64_t pa, uint32_t length,
                                       void *context);

int arm32_resolve_table_memory(uint64_t table_pa, uint32_t table_size,
                               uint32_t alignment,
                               arm32_phys_to_virt_fn phys_to_virt,
                               void *context, void **table_va);

#endif
