/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef KP_ARM_CACHE_H
#define KP_ARM_CACHE_H

#include <stdint.h>

/* ARMv7-A cache/TLB maintenance helpers implemented in cache.S. */
void __arm32_flush_icache_all(void);
void __arm32_flush_tlb_all(void);
void __kp_arm32_clean_dcache_area(const void *start, uint32_t length);
void __flush_dcache_area(const void *start, uint32_t length);
void flush_icache_range(uintptr_t start, uintptr_t end);
void flush_cache_all(void);

#endif /* KP_ARM_CACHE_H */
