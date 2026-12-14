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
 * AArch32 atomic64 operations use the ARMv7 exclusive doubleword pair.
 * The object must be 8-byte aligned; never split this into ordinary 32-bit
 * accesses because that would tear under concurrent readers/writers.
 */
#define __KP_ATOMIC64_OP(name, low_op, high_op) \
static inline void atomic64_##name(s64 value, atomic64_t *v) \
{ \
    s64 old; \
    unsigned int status; \
    asm volatile("1: ldrexd %Q0, %R0, [%2]\\n" \
                 "   " #low_op " %Q0, %Q0, %Q3\\n" \
                 "   " #high_op " %R0, %R0, %R3\\n" \
                 "   strexd %1, %Q0, %R0, [%2]\\n" \
                 "   cmp %1, #0\\n" \
                 "   bne 1b" \
                 : "=&r"(old), "=&r"(status) \
                 : "r"(&v->counter), "r"(value) : "cc", "memory"); \
}
#define __KP_ATOMIC64_OP_RETURN(name, low_op, high_op) \
static inline s64 atomic64_##name##_return(s64 value, atomic64_t *v) \
{ \
    s64 result; \
    unsigned int status; \
    asm volatile("1: ldrexd %Q0, %R0, [%2]\\n" \
                 "   " #low_op " %Q0, %Q0, %Q3\\n" \
                 "   " #high_op " %R0, %R0, %R3\\n" \
                 "   strexd %1, %Q0, %R0, [%2]\\n" \
                 "   cmp %1, #0\\n" \
                 "   bne 1b" \
                 : "=&r"(result), "=&r"(status) \
                 : "r"(&v->counter), "r"(value) : "cc", "memory"); \
    dmb(); \
    return result; \
}

__KP_ATOMIC64_OP(add, adds, adc)
__KP_ATOMIC64_OP(sub, subs, sbc)
__KP_ATOMIC64_OP_RETURN(add, adds, adc)
__KP_ATOMIC64_OP_RETURN(sub, subs, sbc)
#undef __KP_ATOMIC64_OP
#undef __KP_ATOMIC64_OP_RETURN

static inline s64 atomic64_read(const atomic64_t *v)
{
    s64 value;
    asm volatile("ldrexd %Q0, %R0, [%1]\\n"
                 "clrex"
                 : "=&r"(value) : "r"(&v->counter) : "memory");
    return value;
}

static inline void atomic64_set(atomic64_t *v, s64 value)
{
    s64 old;
    unsigned int status;
    asm volatile("1: ldrexd %Q0, %R0, [%2]\\n"
                 "   strexd %1, %Q3, %R3, [%2]\\n"
                 "   cmp %1, #0\\n"
                 "   bne 1b"
                 : "=&r"(old), "=&r"(status)
                 : "r"(&v->counter), "r"(value) : "cc", "memory");
}

static inline s64 atomic64_cmpxchg(atomic64_t *v, s64 old, s64 new)
{
    s64 observed;
    unsigned int status;
    asm volatile("1: ldrexd %Q0, %R0, [%3]\\n"
                 "   cmp %Q0, %Q4\\n"
                 "   cmpeq %R0, %R4\\n"
                 "   bne 2f\\n"
                 "   strexd %1, %Q5, %R5, [%3]\\n"
                 "   cmp %1, #0\\n"
                 "   bne 1b\\n"
                 "2:"
                 : "=&r"(observed), "=&r"(status)
                 : "0"(observed), "r"(&v->counter), "r"(old), "r"(new)
                 : "cc", "memory");
    dmb();
    return observed;
}

static inline s64 atomic64_xchg(atomic64_t *v, s64 value)
{
    s64 old;
    unsigned int status;
    asm volatile("1: ldrexd %Q0, %R0, [%2]\\n"
                 "   strexd %1, %Q3, %R3, [%2]\\n"
                 "   cmp %1, #0\\n"
                 "   bne 1b"
                 : "=&r"(old), "=&r"(status)
                 : "r"(&v->counter), "r"(value) : "cc", "memory");
    dmb();
    return old;
}

#define atomic64_inc(v) atomic64_add(1, (v))
#define atomic64_dec(v) atomic64_sub(1, (v))
#define atomic64_inc_return(v) atomic64_add_return(1, (v))
#define atomic64_dec_return(v) atomic64_sub_return(1, (v))
#define atomic64_add_return_relaxed(i, v) atomic64_add_return((i), (v))
#define atomic64_sub_return_relaxed(i, v) atomic64_sub_return((i), (v))


#endif
