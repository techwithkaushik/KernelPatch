/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef KP_ARM_HOOK_DISPATCH_H
#define KP_ARM_HOOK_DISPATCH_H

#include <stdint.h>
#include "hook_abi.h"

typedef void (*kp_arm32_hook_callback_t)(void *fargs, void *udata);

/*
 * Dispatch callbacks for an already-constructed AAPCS32 fargs object.
 * The caller must hold the chain alive for the entire dispatch and must
 * provide a transit frame whose layout matches the selected fargs structure.
 * These routines do not invoke the origin function or install hooks.
 */
uint32_t kp_arm32_hook_dispatch_before(kp_arm32_hook_chain_t *chain,
                                       void *fargs);
uint32_t kp_arm32_hook_dispatch_after(kp_arm32_hook_chain_t *chain,
                                      void *fargs);
uint32_t kp_arm32_fp_hook_dispatch_before(kp_arm32_fp_hook_chain_t *chain,
                                          void *fargs);
uint32_t kp_arm32_fp_hook_dispatch_after(kp_arm32_fp_hook_chain_t *chain,
                                         void *fargs);

#endif
