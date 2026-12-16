/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "pgtable_memory.h"

int arm32_resolve_table_memory(uint64_t table_pa, uint32_t table_size,
                               uint32_t alignment,
                               arm32_table_map_fn phys_to_virt,
                               void *context, void **table_va)
{
    uint64_t end;
    void *mapped;
    uintptr_t mapped_base;

    if (!table_va)
        return -1;
    *table_va = 0;
    if (!phys_to_virt || table_size == 0u ||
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

    mapped_base = (uintptr_t)mapped;
    if ((mapped_base & ((uintptr_t)alignment - 1u)) != 0u ||
        mapped_base > (~(uintptr_t)0) - (uintptr_t)table_size)
        return -1;

    *table_va = mapped;
    return 0;
}

int arm32_table_entry_address(void *table_va, uint32_t table_size,
                              uint32_t index, uint32_t entry_size,
                              void **entry_va)
{
    uintptr_t base;
    uintptr_t offset;
    uintptr_t address;
    uint32_t count;

    if (!entry_va)
        return -1;
    *entry_va = 0;
    if (!table_va || table_size == 0u ||
        (entry_size != 4u && entry_size != 8u) ||
        (table_size % entry_size) != 0u)
        return -1;

    count = table_size / entry_size;
    if (index >= count)
        return -1;

    base = (uintptr_t)table_va;
    if ((base & ((uintptr_t)entry_size - 1u)) != 0u ||
        base > (~(uintptr_t)0) - (uintptr_t)table_size)
        return -1;

    offset = (uintptr_t)index * (uintptr_t)entry_size;
    if (base > (~(uintptr_t)0) - offset)
        return -1;

    address = base + offset;
    *entry_va = (void *)address;
    return 0;
}

int arm32_table_resolve_for_walk(uint64_t pa, uint32_t size,
                                 uint32_t alignment, uintptr_t *va,
                                 void *opaque)
{
    struct arm32_table_resolver_context *resolver =
        (struct arm32_table_resolver_context *)opaque;
    void *mapped = 0;

    if (!va)
        return -1;
    *va = 0;
    if (!resolver || !resolver->map ||
        arm32_resolve_table_memory(pa, size, alignment, resolver->map,
                                   resolver->context, &mapped) != 0)
        return -1;

    *va = (uintptr_t)mapped;
    return 0;
}
