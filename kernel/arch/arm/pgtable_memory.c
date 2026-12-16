/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "pgtable_memory.h"

int arm32_resolve_table_memory(uint64_t table_pa, uint32_t table_size,
                               uint32_t alignment,
                               arm32_phys_to_virt_fn phys_to_virt,
                               void *context, void **table_va)
{
    uint64_t end;
    void *mapped;

    if (!table_va || !phys_to_virt || table_size == 0u ||
        alignment == 0u || (alignment & (alignment - 1u)) != 0u ||
        (table_pa & ((uint64_t)alignment - 1u)) != 0u)
        return -1;

    if (table_pa > (~(uint64_t)0) - (uint64_t)table_size)
        return -1;
    end = table_pa + (uint64_t)table_size;
    if (end <= table_pa)
        return -1;

    mapped = phys_to_virt(table_pa, table_size, context);
    if (!mapped)
        return -1;

    *table_va = mapped;
    return 0;
}
