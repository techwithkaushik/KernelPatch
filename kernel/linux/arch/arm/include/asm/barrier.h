/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __ASM_BARRIER_H
#define __ASM_BARRIER_H
#define mb() asm volatile("dsb ish" ::: "memory")
#define rmb() asm volatile("dmb ish" ::: "memory")
#define wmb() asm volatile("dmb ishst" ::: "memory")
#define smp_mb() asm volatile("dmb ish" ::: "memory")
#define smp_rmb() asm volatile("dmb ish" ::: "memory")
#define smp_wmb() asm volatile("dmb ishst" ::: "memory")
#define dmb() asm volatile("dmb ish" ::: "memory")
#define smp_store_release(p, v) do { dmb(); *(p) = (v); } while (0)
#define smp_load_acquire(p) ({ __typeof__(*(p)) __v = *(p); dmb(); __v; })
#endif
