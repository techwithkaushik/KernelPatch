/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "pgtable_alloc.h"

struct fixture {
    arm32_table_page_t supplied;
    unsigned int alloc_calls;
    unsigned int zero_calls;
    unsigned int release_calls;
    int alloc_error;
    int zero_error;
    unsigned char memory[ARM32_TABLE_PAGE_SIZE]
        __attribute__((aligned(ARM32_TABLE_PAGE_SIZE)));
};

static int fixture_alloc(uint32_t size, uint32_t alignment,
                         arm32_table_page_t *page, void *opaque)
{
    struct fixture *f = (struct fixture *)opaque;
    f->alloc_calls++;
    assert(size == ARM32_TABLE_PAGE_SIZE);
    assert(alignment == ARM32_TABLE_PAGE_SIZE);
    if (f->alloc_error)
        return -1;
    *page = f->supplied;
    return 0;
}

static int fixture_zero(void *va, uint32_t size, void *opaque)
{
    struct fixture *f = (struct fixture *)opaque;
    f->zero_calls++;
    assert(va == f->supplied.va);
    assert(size == ARM32_TABLE_PAGE_SIZE);
    if (f->zero_error)
        return -1;
    memset(va, 0, size);
    return 0;
}

static void fixture_release(uint64_t pa, void *va, uint32_t size, void *opaque)
{
    struct fixture *f = (struct fixture *)opaque;
    f->release_calls++;
    assert(pa == f->supplied.pa);
    assert(va == f->supplied.va);
    assert(size == f->supplied.size);
}

static void fixture_init(struct fixture *f)
{
    memset(f, 0, sizeof(*f));
    memset(f->memory, 0xa5, sizeof(f->memory));
    f->supplied.pa = 0x12345000ull;
    f->supplied.va = f->memory;
    f->supplied.size = ARM32_TABLE_PAGE_SIZE;
}

static void test_success_and_ownership(void)
{
    struct fixture f;
    arm32_table_page_t page = { 0xdeadbeefull, (void *)(uintptr_t)1u, 7u };
    fixture_init(&f);

    assert(arm32_alloc_table_page(fixture_alloc, fixture_zero, fixture_release,
                                  &f, &page) == 0);
    assert(f.alloc_calls == 1u && f.zero_calls == 1u && f.release_calls == 0u);
    assert(page.pa == f.supplied.pa && page.va == f.supplied.va);
    for (unsigned int i = 0; i < sizeof(f.memory); i++)
        assert(f.memory[i] == 0u);

    arm32_release_table_page(fixture_release, &f, &page);
    assert(f.release_calls == 1u);
    assert(page.pa == 0u && page.va == NULL && page.size == 0u);
}

static void test_zero_failure_rolls_back(void)
{
    struct fixture f;
    arm32_table_page_t page = { 0xdeadbeefull, (void *)(uintptr_t)1u, 7u };
    fixture_init(&f);
    f.zero_error = 1;
    assert(arm32_alloc_table_page(fixture_alloc, fixture_zero, fixture_release,
                                  &f, &page) == -1);
    assert(f.release_calls == 1u);
    assert(page.pa == 0u && page.va == NULL && page.size == 0u);
}

static void test_invalid_allocator_results_roll_back(void)
{
    struct fixture f;
    arm32_table_page_t page = { 0 };
    fixture_init(&f);
    f.supplied.pa++;
    assert(arm32_alloc_table_page(fixture_alloc, fixture_zero, fixture_release,
                                  &f, &page) == -1);
    assert(f.release_calls == 1u && f.zero_calls == 0u);

    fixture_init(&f);
    f.supplied.size--;
    assert(arm32_alloc_table_page(fixture_alloc, fixture_zero, fixture_release,
                                  &f, &page) == -1);
    assert(f.release_calls == 1u && f.zero_calls == 0u);

    fixture_init(&f);
    f.supplied.va = (void *)(f.memory + 1u);
    assert(arm32_alloc_table_page(fixture_alloc, fixture_zero, fixture_release,
                                  &f, &page) == -1);
    assert(f.release_calls == 1u && f.zero_calls == 0u);
}

static void test_callback_errors_and_arguments(void)
{
    struct fixture f;
    arm32_table_page_t page = { 0 };
    fixture_init(&f);
    f.alloc_error = 1;
    page.pa = 0xdeadbeefull;
    page.va = (void *)(uintptr_t)1u;
    page.size = 7u;
    assert(arm32_alloc_table_page(fixture_alloc, fixture_zero, fixture_release,
                                  &f, &page) == -1);
    assert(f.release_calls == 0u && f.zero_calls == 0u);
    assert(page.pa == 0u && page.va == NULL && page.size == 0u);

    fixture_init(&f);
    assert(arm32_alloc_table_page(NULL, fixture_zero, fixture_release,
                                  &f, &page) == -1);
    assert(arm32_alloc_table_page(fixture_alloc, NULL, fixture_release,
                                  &f, &page) == -1);
    assert(arm32_alloc_table_page(fixture_alloc, fixture_zero, NULL,
                                  &f, &page) == -1);
    assert(arm32_alloc_table_page(fixture_alloc, fixture_zero, fixture_release,
                                  &f, NULL) == -1);
    assert(f.alloc_calls == 0u);
}

int main(void)
{
    test_success_and_ownership();
    test_zero_failure_rolls_back();
    test_invalid_allocator_results_roll_back();
    test_callback_errors_and_arguments();
    return 0;
}
