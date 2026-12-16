/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef KP_ARM_HOOK_ABI_H
#define KP_ARM_HOOK_ABI_H

/*
 * AAPCS32 hook transit data contract.
 *
 * This header defines only the register snapshot consumed by a future ARM32
 * transit implementation. It does NOT provide executable transit stubs,
 * chain dispatch, stack-argument copying, text patching, or synchronization.
 * Do not remove the CONFIG_ARM32 guard in the shared hook API on the strength
 * of this layout alone.
 */
#include <stddef.h>
#include <stdint.h>

#define KP_ARM32_HOOK_MAX_ARGS 12u
#define KP_ARM32_HOOK_LOCAL_WORDS 8u
#define KP_ARM32_HOOK_CHAIN_SLOTS 16u
#define KP_ARM32_FP_HOOK_CHAIN_SLOTS 32u

enum kp_arm32_hook_reg {
    KP_ARM32_HOOK_R0 = 0,
    KP_ARM32_HOOK_R1,
    KP_ARM32_HOOK_R2,
    KP_ARM32_HOOK_R3,
    KP_ARM32_HOOK_CORE_REGS
};

/*
 * Raw AAPCS32 call-site snapshot. args_r0_r3 are unmodified 32-bit core
 * argument registers; stack_args points at the caller's argument area at the
 * instant of entry. Keeping the raw words avoids incorrectly treating each
 * C argument as a 64-bit slot (AAPCS32 64-bit values consume aligned register
 * pairs or stack words). The transit stub must capture these before calling C.
 */
typedef struct kp_arm32_hook_frame {
    uint32_t chain;             /* 32-bit kernel virtual pointer */
    uint32_t skip_origin;
    uint32_t local[KP_ARM32_HOOK_LOCAL_WORDS];
    uint32_t return_r0;
    uint32_t return_r1;         /* valid for 64-bit scalar returns */
    uint32_t args_r0_r3[KP_ARM32_HOOK_CORE_REGS];
    uint32_t caller_sp;         /* original SP, before transit's own frame */
    uint32_t caller_lr;
    uint32_t saved_cpsr;
    uint32_t stack_args;        /* original SP; not owned or copied by frame */
} kp_arm32_hook_frame_t;

/* Fixed-width chain metadata; pointers are explicit 32-bit kernel VAs. */
typedef struct kp_arm32_hook_chain {
    uint32_t origin;
    uint32_t replacement;
    uint32_t relocated;
    uint32_t transit;
    uint32_t max_items;
    uint32_t item_states[KP_ARM32_HOOK_CHAIN_SLOTS];
    uint32_t udata[KP_ARM32_HOOK_CHAIN_SLOTS];
    uint32_t befores[KP_ARM32_HOOK_CHAIN_SLOTS];
    uint32_t afters[KP_ARM32_HOOK_CHAIN_SLOTS];
} kp_arm32_hook_chain_t;

typedef struct kp_arm32_fp_hook_chain {
    uint32_t slot_address;
    uint32_t replacement;
    uint32_t origin_value;
    uint32_t max_items;
    uint32_t item_states[KP_ARM32_FP_HOOK_CHAIN_SLOTS];
    uint32_t udata[KP_ARM32_FP_HOOK_CHAIN_SLOTS];
    uint32_t befores[KP_ARM32_FP_HOOK_CHAIN_SLOTS];
    uint32_t afters[KP_ARM32_FP_HOOK_CHAIN_SLOTS];
} kp_arm32_fp_hook_chain_t;

#if defined(__cplusplus)
#define KP_ARM32_ABI_ASSERT(c, m) static_assert((c), m)
#else
#define KP_ARM32_ABI_ASSERT(c, m) _Static_assert((c), m)
#endif

KP_ARM32_ABI_ASSERT(sizeof(uint32_t) == 4, "AAPCS32 words must be 32-bit");
KP_ARM32_ABI_ASSERT(offsetof(kp_arm32_hook_frame_t, chain) == 0,
                    "chain must be the first frame field");
KP_ARM32_ABI_ASSERT(offsetof(kp_arm32_hook_frame_t, local) == 8,
                    "local data offset changed");
KP_ARM32_ABI_ASSERT(offsetof(kp_arm32_hook_frame_t, return_r0) == 40,
                    "return register offset changed");
KP_ARM32_ABI_ASSERT(offsetof(kp_arm32_hook_frame_t, args_r0_r3) == 48,
                    "core argument register offset changed");
KP_ARM32_ABI_ASSERT(offsetof(kp_arm32_hook_frame_t, caller_sp) == 64,
                    "caller SP offset changed");
KP_ARM32_ABI_ASSERT(sizeof(kp_arm32_hook_frame_t) == 80,
                    "hook frame size changed");
KP_ARM32_ABI_ASSERT(sizeof(kp_arm32_hook_chain_t) == 276,
                    "inline hook chain layout changed");
KP_ARM32_ABI_ASSERT(sizeof(kp_arm32_fp_hook_chain_t) == 528,
                    "function-pointer chain layout changed");

#undef KP_ARM32_ABI_ASSERT
#endif
