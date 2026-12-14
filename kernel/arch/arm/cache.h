/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef KP_ARM_CACHE_H
#define KP_ARM_CACHE_H

#include <stddef.h>
#include <stdint.h>

/* Shared cache API implemented by the selected architecture backend. */
void flush_icache_all(void);
void flush_icache_range(unsigned long start, unsigned long end);
void __flush_dcache_area(void *addr, size_t len);
void __kp_arm32_clean_dcache_area(const void *addr, size_t len);

static inline void local_flush_icache_all(void)
{
    __asm__ volatile("mcr p15, 0, %0, c7, c5, 0" : : "r"(0) : "memory");
    __asm__ volatile("dsb ish" ::: "memory");
    __asm__ volatile("isb" ::: "memory");
}

static inline void dmb(void)
{
    __asm__ volatile("dmb ish" ::: "memory");
}

static inline void dsb(void)
{
    __asm__ volatile("dsb ish" ::: "memory");
}

static inline void isb(void)
{
    __asm__ volatile("isb" ::: "memory");
}

#endif
