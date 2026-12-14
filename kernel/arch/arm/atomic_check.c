/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Compile-only coverage for the ARMv7 atomic primitives.
 *
 * Keep this translation unit in the isolated arm32-backend-check target so
 * assembler constraints and instruction availability are checked even when
 * normal backend code does not happen to instantiate every inline operation.
 */
#include <asm/atomic.h>

__attribute__((used, noinline))
int arm32_atomic_compile_check(atomic_t *value, atomic64_t *value64,
                               int addend, s64 addend64)
{
    int old = atomic_read(value);

    atomic_set(value, old);
    atomic_add(addend, value);
    atomic_sub(addend, value);
    old += atomic_add_return(addend, value);
    old += atomic_sub_return(addend, value);
    old += atomic_cmpxchg(value, old, addend);
    old += atomic_xchg(value, addend);
    atomic_inc(value);
    atomic_dec(value);
    old += atomic_inc_return(value);
    old += atomic_dec_return(value);
    old += atomic_inc_and_test(value);
    old += atomic_dec_and_test(value);

    atomic64_set(value64, addend64);
    atomic64_add(addend64, value64);
    atomic64_sub(addend64, value64);
    addend64 += atomic64_add_return(addend64, value64);
    addend64 += atomic64_sub_return(addend64, value64);
    addend64 += atomic64_cmpxchg(value64, addend64, 1);
    addend64 += atomic64_xchg(value64, addend64);
    addend64 += atomic64_read(value64);
    atomic64_inc(value64);
    atomic64_dec(value64);
    addend64 += atomic64_inc_return(value64);
    addend64 += atomic64_dec_return(value64);

    return old ^ (int)addend64;
}
