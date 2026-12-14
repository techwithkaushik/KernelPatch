/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __ASM_CMPXCHG_H
#define __ASM_CMPXCHG_H

#include <ktypes.h>
#include <asm/barrier.h>

/*
 * ARMv7-A exclusive-access primitives. These operate on naturally aligned
 * 1/2/4-byte objects. 64-bit operations are deliberately not exposed here:
 * they require an LDREXD/STREXD pair and 8-byte alignment guarantees.
 */
static inline unsigned long __xchg(unsigned long value, volatile void *ptr, int size)
{
    unsigned long old, status;

    /*
     * xchg() has full-barrier semantics. The exclusive access sequence only
     * makes the read/modify/write atomic; it does not order surrounding
     * accesses, so bracket it with DMB on ARMv7.
     */
    dmb();
    switch (size) {
    case 1:
        asm volatile("1: ldrexb %0, [%2]\\n"
                     "   strexb %1, %3, [%2]\\n"
                     "   cmp %1, #0\\n"
                     "   bne 1b"
                     : "=&r"(old), "=&r"(status)
                     : "r"(ptr), "r"(value)
                     : "cc", "memory");
        break;
    case 2:
        asm volatile("1: ldrexh %0, [%2]\\n"
                     "   strexh %1, %3, [%2]\\n"
                     "   cmp %1, #0\\n"
                     "   bne 1b"
                     : "=&r"(old), "=&r"(status)
                     : "r"(ptr), "r"(value)
                     : "cc", "memory");
        break;
    case 4:
        asm volatile("1: ldrex %0, [%2]\\n"
                     "   strex %1, %3, [%2]\\n"
                     "   cmp %1, #0\\n"
                     "   bne 1b"
                     : "=&r"(old), "=&r"(status)
                     : "r"(ptr), "r"(value)
                     : "cc", "memory");
        break;
    default:
        __builtin_trap();
    }
    dmb();
    return old;
}

#define xchg(ptr, value) \
    ((__typeof__(*(ptr)))__xchg((unsigned long)(value), (ptr), sizeof(*(ptr))))

static inline unsigned long __cmpxchg(volatile void *ptr, unsigned long expected,
                                      unsigned long desired, int size)
{
    unsigned long old, status;
    switch (size) {
    case 1:
        do {
            asm volatile("ldrexb %0, [%2]\n"
                         "cmp %0, %3\n"
                         "bne 2f\n"
                         "strexb %1, %4, [%2]\n"
                         "2:"
                         : "=&r"(old), "=&r"(status)
                         : "r"(ptr), "r"(expected), "r"(desired)
                         : "cc", "memory");
        } while (old == expected && status != 0);
        return old;
    case 2:
        do {
            asm volatile("ldrexh %0, [%2]\n"
                         "cmp %0, %3\n"
                         "bne 2f\n"
                         "strexh %1, %4, [%2]\n"
                         "2:"
                         : "=&r"(old), "=&r"(status)
                         : "r"(ptr), "r"(expected), "r"(desired)
                         : "cc", "memory");
        } while (old == expected && status != 0);
        return old;
    case 4:
        do {
            asm volatile("ldrex %0, [%2]\n"
                         "cmp %0, %3\n"
                         "bne 2f\n"
                         "strex %1, %4, [%2]\n"
                         "2:"
                         : "=&r"(old), "=&r"(status)
                         : "r"(ptr), "r"(expected), "r"(desired)
                         : "cc", "memory");
        } while (old == expected && status != 0);
        return old;
    default:
        __builtin_trap();
    }
}

#define cmpxchg_local(ptr, old, new) \
    ((__typeof__(*(ptr)))__cmpxchg((ptr), (unsigned long)(old), \
                                   (unsigned long)(new), sizeof(*(ptr))))
#define cmpxchg(ptr, old, new) \
    ({ __typeof__(*(ptr)) __old; dmb(); __old = cmpxchg_local((ptr), (old), (new)); dmb(); __old; })

#endif
