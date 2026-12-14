/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef KP_ANDROID_COMPAT_ERROR_H
#define KP_ANDROID_COMPAT_ERROR_H

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static inline void error(int status, int errnum, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    if (errnum) {
        fprintf(stderr, ": %s", strerror(errnum));
    }
    fputc('\n', stderr);
    if (status) {
        exit(status);
    }
}

#endif
