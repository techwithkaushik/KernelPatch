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
    unsigned char memory[4096];
};

static void *fixture_map(uint64_t pa, uint32_t size, void *opaque)
{
    struct fixture *f = (struct fixture *)opaque;
    f->calls++;
    assert(pa == f->expected_pa);
    assert(size == f->expected_size);
    return f->return_null ? NULL : f->memory;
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
    assert(va == (void *)(uintptr_t)0x1u);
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
    return 0;
}
