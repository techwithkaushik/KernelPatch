/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef KP_ARM_PGTABLE_ALLOC_H
#define KP_ARM_PGTABLE_ALLOC_H

#include <stdint.h>
#include "pgtable_memory.h"

#define ARM32_TABLE_PAGE_SIZE 4096u

/*
 * Platform callbacks are deliberately injected: this layer does not guess
 * how a kernel obtains physically contiguous pages or maps them.
 *
 * alloc() returns one physically contiguous page and its writable VA.
 * zero() must synchronously clear the complete page. release() relinquishes
 * exactly that allocation. On alloc() failure the callback owns its own
 * rollback; after alloc() succeeds this wrapper owns rollback until success.
 */
typedef struct {
    uint64_t pa;
    void *va;
    uint32_t size;
} arm32_table_page_t;

typedef int (*arm32_table_alloc_fn)(uint32_t size, uint32_t alignment,
                                    arm32_table_page_t *page, void *context);
typedef int (*arm32_table_zero_fn)(void *va, uint32_t size, void *context);
typedef void (*arm32_table_release_fn)(uint64_t pa, void *va, uint32_t size,
                                       void *context);

/*
 * Allocate and zero one 4 KiB page-table page. On success ownership transfers
 * to the caller, which must eventually call arm32_release_table_page().
 * On validation/zero failure the allocation is released and *page_out stays
 * untouched. This does not install descriptors or publish a table to hardware.
 */
int arm32_alloc_table_page(arm32_table_alloc_fn alloc,
                           arm32_table_zero_fn zero,
                           arm32_table_release_fn release,
                           void *context,
                           arm32_table_page_t *page_out);

void arm32_release_table_page(arm32_table_release_fn release,
                              void *context, arm32_table_page_t *page);

#endif
