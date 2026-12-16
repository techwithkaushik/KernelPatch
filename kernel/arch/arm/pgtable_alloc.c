/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "pgtable_alloc.h"

int arm32_alloc_table_page(arm32_table_alloc_fn alloc,
                           arm32_table_zero_fn zero,
                           arm32_table_release_fn release,
                           void *context,
                           arm32_table_page_t *page_out)
{
    arm32_table_page_t page;
    uintptr_t va;

    if (!page_out)
        return -1;
    page_out->pa = 0;
    page_out->va = 0;
    page_out->size = 0;
    if (!alloc || !zero || !release)
        return -1;

    page.pa = 0;
    page.va = 0;
    page.size = 0;
    if (alloc(ARM32_TABLE_PAGE_SIZE, ARM32_TABLE_PAGE_SIZE,
              &page, context) != 0)
        return -1;

    va = (uintptr_t)page.va;
    if (!page.va || page.size != ARM32_TABLE_PAGE_SIZE ||
        (page.pa & (ARM32_TABLE_PAGE_SIZE - 1u)) != 0u ||
        page.pa > (~(uint64_t)0) - ARM32_TABLE_PAGE_SIZE ||
        (va & (ARM32_TABLE_PAGE_SIZE - 1u)) != 0u ||
        va > (~(uintptr_t)0) - ARM32_TABLE_PAGE_SIZE) {
        release(page.pa, page.va, page.size, context);
        return -1;
    }

    if (zero(page.va, ARM32_TABLE_PAGE_SIZE, context) != 0) {
        release(page.pa, page.va, page.size, context);
        return -1;
    }

    *page_out = page;
    return 0;
}

void arm32_release_table_page(arm32_table_release_fn release,
                              void *context, arm32_table_page_t *page)
{
    if (!release || !page || !page->va || page->size != ARM32_TABLE_PAGE_SIZE)
        return;

    release(page->pa, page->va, page->size, context);
    page->pa = 0;
    page->va = 0;
    page->size = 0;
}
