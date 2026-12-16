/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include "pgtable_memory.h"

struct fixture {
    uint64_t expected_pa;
    uint32_t expected_size;
    unsigned int calls;
    int return_null;
    int misalign;
    unsigned char memory[4096] __attribute__((aligned(4096)));
};

static void *fixture_map(uint64_t pa, uint32_t size, void *opaque)
{
    struct fixture *f = (struct fixture *)opaque;
    f->calls++;
    assert(pa == f->expected_pa);
    assert(size == f->expected_size);
    if (f->return_null)
        return NULL;
    return f->misalign ? (void *)(f->memory + 1u) : f->memory;
}

static void test_valid_mapping(void)
{
    struct fixture f = { .expected_pa = 0x12345000ull,
                         .expected_size = 4096u };
    void *va = NULL;

    assert(arm32_resolve_table_memory(f.expected_pa, f.expected_size, 4096u,
                                      fixture_map, &f, &va) == 0);
    assert(va == f.memory);
    assert(f.calls == 1u);
}

static void test_reject_invalid_inputs(void)
{
    struct fixture f = { .expected_pa = 0x12345000ull,
                         .expected_size = 4096u };
    void *va = (void *)(uintptr_t)0x1u;

    assert(arm32_resolve_table_memory(0x12345000ull, 4096u, 4096u,
                                      NULL, &f, &va) == -1);
    assert(arm32_resolve_table_memory(0x12345000ull, 4096u, 4096u,
                                      fixture_map, &f, NULL) == -1);
    assert(arm32_resolve_table_memory(0x12345000ull, 0u, 4096u,
                                      fixture_map, &f, &va) == -1);
    assert(arm32_resolve_table_memory(0x12345000ull, 4096u, 0u,
                                      fixture_map, &f, &va) == -1);
    assert(arm32_resolve_table_memory(0x12345000ull, 4096u, 3000u,
                                      fixture_map, &f, &va) == -1);
    assert(arm32_resolve_table_memory(0x12345001ull, 4096u, 4096u,
                                      fixture_map, &f, &va) == -1);
    assert(arm32_resolve_table_memory(UINT64_MAX - 7u, 16u, 1u,
                                      fixture_map, &f, &va) == -1);
    assert(f.calls == 0u);
    assert(va == NULL);
}

static void test_walker_resolver_adapter(void)
{
    struct fixture f = { .expected_pa = 0x9000ull,
                         .expected_size = 1024u };
    struct arm32_table_resolver_context resolver = {
        .map = fixture_map,
        .context = &f,
    };
    uintptr_t va = 0u;

    assert(arm32_table_resolve_for_walk(f.expected_pa, 1024u, 1024u,
                                        &va, &resolver) == 0);
    assert(va == (uintptr_t)f.memory);
    assert(f.calls == 1u);

    va = (uintptr_t)0x1234u;
    resolver.map = NULL;
    assert(arm32_table_resolve_for_walk(f.expected_pa, 1024u, 1024u,
                                        &va, &resolver) == -1);
    assert(va == 0u);
}

static void test_entry_address(void)
{
    unsigned char table[4096] __attribute__((aligned(8)));
    void *entry = NULL;

    assert(arm32_table_entry_address(table, sizeof(table), 0u, 4u,
                                     &entry) == 0);
    assert(entry == (void *)&table[0]);
    assert(arm32_table_entry_address(table, sizeof(table), 1023u, 4u,
                                     &entry) == 0);
    assert(entry == (void *)&table[4092]);
    assert(arm32_table_entry_address(table, sizeof(table), 511u, 8u,
                                     &entry) == 0);
    assert(entry == (void *)&table[4088]);

    entry = (void *)(uintptr_t)0x1u;
    assert(arm32_table_entry_address(table, sizeof(table), 1024u, 4u,
                                     &entry) == -1);
    assert(entry == NULL);
    assert(arm32_table_entry_address(table, sizeof(table), 512u, 8u,
                                     &entry) == -1);
    assert(arm32_table_entry_address(table, sizeof(table), 0u, 2u,
                                     &entry) == -1);
    assert(arm32_table_entry_address(table, sizeof(table), 0u, 16u,
                                     &entry) == -1);
    assert(arm32_table_entry_address(table, sizeof(table) - 1u, 0u, 8u,
                                     &entry) == -1);
    assert(arm32_table_entry_address(NULL, sizeof(table), 0u, 4u,
                                     &entry) == -1);
    assert(arm32_table_entry_address(table, sizeof(table), 0u, 4u,
                                     NULL) == -1);

    /* A valid entry start is insufficient if the complete table wraps. */
    entry = (void *)(uintptr_t)0x1u;
    assert(arm32_table_entry_address(
               (void *)(uintptr_t)(~(uintptr_t)0 - 7u), 8u, 0u, 8u,
               &entry) == -1);
    assert(entry == NULL);
    entry = (void *)(uintptr_t)0x1u;
    assert(arm32_table_entry_address(
               (void *)(uintptr_t)(~(uintptr_t)0 - 3u), 4u, 0u, 4u,
               &entry) == -1);
    assert(entry == NULL);
}

static void test_misaligned_mapping(void)
{
    struct fixture f = { .expected_pa = 0x4000ull,
                         .expected_size = 1024u,
                         .misalign = 1 };
    void *va = NULL;

    assert(arm32_resolve_table_memory(f.expected_pa, f.expected_size, 1024u,
                                      fixture_map, &f, &va) == -1);
    assert(va == NULL);
    assert(f.calls == 1u);
}

static void test_null_mapping(void)
{
    struct fixture f = { .expected_pa = 0x8000ull,
                         .expected_size = 1024u,
                         .return_null = 1 };
    void *va = NULL;

    assert(arm32_resolve_table_memory(f.expected_pa, f.expected_size, 1024u,
                                      fixture_map, &f, &va) == -1);
    assert(va == NULL);
    assert(f.calls == 1u);
}

int main(void)
{
    test_valid_mapping();
    test_reject_invalid_inputs();
    test_null_mapping();
    test_misaligned_mapping();
    test_entry_address();
    test_walker_resolver_adapter();
    return 0;
}
