/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef KP_ARM32_CACHE_H
#define KP_ARM32_CACHE_H

#include <stddef.h>
#include <stdint.h>

/* ARMv7-A CP15-backed routines; end addresses are exclusive. */
void kp_arm32_flush_icache_all(void);
void kp_arm32_clean_dcache_area(const void *addr, size_t len);
void kp_arm32_flush_dcache_area(const void *addr, size_t len);
void kp_arm32_flush_icache_range(unsigned long start, unsigned long end);

static inline void kp_arm32_dmb(void)
{
    __asm__ volatile("dmb ish" ::: "memory");
}

static inline void kp_arm32_dsb(void)
{
    __asm__ volatile("dsb ish" ::: "memory");
}

static inline void kp_arm32_isb(void)
{
    __asm__ volatile("isb" ::: "memory");
}

#endif
