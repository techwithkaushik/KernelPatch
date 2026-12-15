/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Runtime test for the AAPCS32 setjmp/longjmp used by puff. */
#include <stdint.h>
#include "../../../base/puff/puff_port.h"

_Static_assert(sizeof(unsigned long) == 4, "test must use the AAPCS32 data model");
_Static_assert(sizeof(jmp_buf) == 64, "puff jmp_buf must remain 64 bytes");

static jmp_buf env;
static volatile int marker;

extern int arm32_test_setjmp_callee_saved(void);

static uintptr_t read_sp(void)
{
    uintptr_t value;
    __asm__ volatile("mov %0, sp" : "=r"(value));
    return value;
}

int main(void)
{
    uintptr_t sp_before = read_sp();
    if ((sp_before & 7u) != 0)
        return 3;

    int value = setjmp(env);
    if (value == 0) {
        marker = 0x1357;
        longjmp(env, 7);
    }
    if (value != 7 || marker != 0x1357)
        return 1;
    if (read_sp() != sp_before)
        return 4;

    value = setjmp(env);
    if (value == 0)
        longjmp(env, 0);
    if (value != 1)
        return 2;
    if (read_sp() != sp_before)
        return 5;

    if (arm32_test_setjmp_callee_saved() != 0)
        return 6;

    return 0;
}
