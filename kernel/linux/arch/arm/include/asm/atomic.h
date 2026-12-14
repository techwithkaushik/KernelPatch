/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __ASM_ATOMIC_H
#define __ASM_ATOMIC_H

#include <ktypes.h>
#include <asm/barrier.h>
#include <asm/cmpxchg.h>

#define ATOMIC_INIT(i) { (i) }
#define atomic_read(v) (*(volatile int *)&((v)->counter))
#define atomic_set(v, i) (((v)->counter) = (i))

#define __KP_ATOMIC_OP(name, insn)                                      \
static inline void atomic_##name(int value, atomic_t *v)                 \
{                                                                        \
    unsigned int old, status;                                            \
    asm volatile("1: ldrex %0, [%2]\n"                                  \
                 "   " #insn " %0, %0, %3\n"                             \
                 "   strex %1, %0, [%2]\n"                              \
                 "   cmp %1, #0\n"                                      \
                 "   bne 1b"                                             \
                 : "=&r"(old), "=&r"(status)                             \
                 : "r"(&v->counter), "r"(value) : "cc", "memory");       \
}
#define __KP_ATOMIC_OP_RETURN(name, insn)                                \
static inline int atomic_##name##_return(int value, atomic_t *v)         \
{                                                                        \
    unsigned int old, status;                                            \
    asm volatile("1: ldrex %0, [%2]\n"                                  \
                 "   " #insn " %0, %0, %3\n"                             \
                 "   strex %1, %0, [%2]\n"                              \
                 "   cmp %1, #0\n"                                      \
                 "   bne 1b"                                             \
                 : "=&r"(old), "=&r"(status)                             \
                 : "r"(&v->counter), "r"(value) : "cc", "memory");       \
    dmb(); return (int)old;                                               \
}

__KP_ATOMIC_OP(add, add)
__KP_ATOMIC_OP(sub, sub)
__KP_ATOMIC_OP_RETURN(add, add)
__KP_ATOMIC_OP_RETURN(sub, sub)
#undef __KP_ATOMIC_OP
#undef __KP_ATOMIC_OP_RETURN

static inline int atomic_cmpxchg(atomic_t *v, int old, int new)
{
    return (int)cmpxchg(&v->counter, old, new);
}
#define atomic_xchg(v, new_value) xchg(&((v)->counter), (new_value))
#define atomic_inc(v) atomic_add(1, (v))
#define atomic_dec(v) atomic_sub(1, (v))
#define atomic_inc_return(v) atomic_add_return(1, (v))
#define atomic_dec_return(v) atomic_sub_return(1, (v))
#define atomic_inc_and_test(v) (atomic_inc_return(v) == 0)
#define atomic_dec_and_test(v) (atomic_dec_return(v) == 0)
#define atomic_add_return_relaxed(i, v) atomic_add_return((i), (v))
#define atomic_sub_return_relaxed(i, v) atomic_sub_return((i), (v))

/*
 * atomic64_t is intentionally not implemented in this first ARMv7 layer.
 * Do not silently emulate it with non-atomic 32-bit loads/stores. Add the
 * LDREXD/STREXD implementation together with alignment and SMP tests.
 */

#endif
