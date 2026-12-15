/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Runtime test for the AAPCS32 setjmp/longjmp used by puff. */
#include "../../../base/puff/puff_port.h"

static jmp_buf env;
static volatile int marker;

int main(void)
{
    int value = setjmp(env);
    if (value == 0) {
        marker = 0x1357;
        longjmp(env, 7);
    }
    if (value != 7 || marker != 0x1357)
        return 1;

    value = setjmp(env);
    if (value == 0)
        longjmp(env, 0);
    if (value != 1)
        return 2;

    return 0;
}
