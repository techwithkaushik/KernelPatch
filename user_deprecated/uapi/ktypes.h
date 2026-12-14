/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Userspace compatibility header for the deprecated supercall client.
 *
 * The kernel's internal ktypes.h is freestanding and redeclares Linux
 * kernel ABI types. It must not be included by an Android NDK userspace
 * executable. The legacy UAPI declarations only need the libc uid_t type.
 */
#ifndef KP_USERSPACE_UAPI_KTYPES_H
#define KP_USERSPACE_UAPI_KTYPES_H

#include <stdint.h>
#include <sys/types.h>

#endif
