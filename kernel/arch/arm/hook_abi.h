/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef KP_ARM_HOOK_ABI_H
#define KP_ARM_HOOK_ABI_H

/*
 * AAPCS32 hook ABI groundwork, deliberately isolated from hook.h.
 *
 * These structures define callback argument layouts and a raw entry snapshot.
 * They are not a binary-compatible replacement for hook_chain_t/fp_hook_chain_t:
 * those contain architecture-specific hook_t storage and remain unsupported
 * until the ARM32 hook installer, transit stubs and dispatcher are integrated.
 */
#include <stddef.h>
#include <stdint.h>

#define KP_ARM32_HOOK_MAX_ARGS 12u
#define KP_ARM32_HOOK_LOCAL_WORDS 8u

enum kp_arm32_hook_reg {
    KP_ARM32_HOOK_R0 = 0,
    KP_ARM32_HOOK_R1,
    KP_ARM32_HOOK_R2,
    KP_ARM32_HOOK_R3,
    KP_ARM32_HOOK_CORE_REGS
};

/* Raw entry state. stack_args is the original caller SP, not copied storage. */
typedef struct kp_arm32_hook_frame {
    uint32_t chain;
    uint32_t skip_origin;
    uint64_t local[KP_ARM32_HOOK_LOCAL_WORDS];
    uint64_t return_value;
    uint32_t args_r0_r3[KP_ARM32_HOOK_CORE_REGS];
    uint32_t caller_sp;
    uint32_t caller_lr;
    uint32_t saved_cpsr;
    uint32_t stack_args;
} kp_arm32_hook_frame_t;

/*
 * Callback-facing layouts mirror hook_fargs0_t / hook_fargs4_t /
 * hook_fargs8_t / hook_fargs12_t using AAPCS32 pointer width. The argument
 * slots intentionally remain uint64_t, matching the public callback API;
 * assembly/C marshalling must still obey AAPCS32 even-register-pair rules.
 */
typedef struct kp_arm32_hook_fargs0 {
    uint32_t chain;
    int32_t skip_origin;
    uint64_t local[KP_ARM32_HOOK_LOCAL_WORDS];
    uint64_t ret;
} kp_arm32_hook_fargs0_t;

typedef struct kp_arm32_hook_fargs4 {
    uint32_t chain;
    int32_t skip_origin;
    uint64_t local[KP_ARM32_HOOK_LOCAL_WORDS];
    uint64_t ret;
    uint64_t args[4];
} kp_arm32_hook_fargs4_t;

typedef struct kp_arm32_hook_fargs8 {
    uint32_t chain;
    int32_t skip_origin;
    uint64_t local[KP_ARM32_HOOK_LOCAL_WORDS];
    uint64_t ret;
    uint64_t args[8];
} kp_arm32_hook_fargs8_t;

#define KP_ARM32_HOOK_CHAIN_SLOTS 16u
#define KP_ARM32_FP_HOOK_CHAIN_SLOTS 32u
#define KP_ARM32_CHAIN_EMPTY 0u
#define KP_ARM32_CHAIN_READY 1u
#define KP_ARM32_CHAIN_BUSY 2u

typedef struct kp_arm32_hook_chain {
    uint32_t origin;
    uint32_t replacement;
    uint32_t relocated;
    uint32_t transit;
    uint32_t max_items;
    volatile uint32_t states[KP_ARM32_HOOK_CHAIN_SLOTS];
    uint32_t udata[KP_ARM32_HOOK_CHAIN_SLOTS];
    uint32_t befores[KP_ARM32_HOOK_CHAIN_SLOTS];
    uint32_t afters[KP_ARM32_HOOK_CHAIN_SLOTS];
} kp_arm32_hook_chain_t;

typedef struct kp_arm32_fp_hook_chain {
    uint32_t slot_address;
    uint32_t replacement;
    uint32_t origin_value;
    uint32_t max_items;
    volatile uint32_t states[KP_ARM32_FP_HOOK_CHAIN_SLOTS];
    uint32_t udata[KP_ARM32_FP_HOOK_CHAIN_SLOTS];
    uint32_t befores[KP_ARM32_FP_HOOK_CHAIN_SLOTS];
    uint32_t afters[KP_ARM32_FP_HOOK_CHAIN_SLOTS];
} kp_arm32_fp_hook_chain_t;

typedef struct kp_arm32_hook_fargs12 {
    uint32_t chain;
    int32_t skip_origin;
    uint64_t local[KP_ARM32_HOOK_LOCAL_WORDS];
    uint64_t ret;
    uint64_t args[12];
} kp_arm32_hook_fargs12_t;

#if defined(__cplusplus)
#define KP_ARM32_ABI_ASSERT(c, m) static_assert((c), m)
#else
#define KP_ARM32_ABI_ASSERT(c, m) _Static_assert((c), m)
#endif

KP_ARM32_ABI_ASSERT(sizeof(uint32_t) == 4, "AAPCS32 words must be 32-bit");
KP_ARM32_ABI_ASSERT(offsetof(kp_arm32_hook_frame_t, local) == 8,
                    "entry local offset changed");
KP_ARM32_ABI_ASSERT(offsetof(kp_arm32_hook_frame_t, args_r0_r3) == 80,
                    "entry argument register offset changed");
KP_ARM32_ABI_ASSERT(offsetof(kp_arm32_hook_frame_t, caller_sp) == 96,
                    "entry caller SP offset changed");
KP_ARM32_ABI_ASSERT(sizeof(kp_arm32_hook_frame_t) == 112,
                    "entry frame size changed");
KP_ARM32_ABI_ASSERT(offsetof(kp_arm32_hook_fargs0_t, local) == 8,
                    "fargs0 local offset changed");
KP_ARM32_ABI_ASSERT(offsetof(kp_arm32_hook_fargs0_t, ret) == 72,
                    "fargs0 return offset changed");
KP_ARM32_ABI_ASSERT(sizeof(kp_arm32_hook_fargs0_t) == 80,
                    "fargs0 size changed");
KP_ARM32_ABI_ASSERT(offsetof(kp_arm32_hook_fargs4_t, args) == 80,
                    "fargs4 arguments offset changed");
KP_ARM32_ABI_ASSERT(sizeof(kp_arm32_hook_fargs4_t) == 112,
                    "fargs4 size changed");
KP_ARM32_ABI_ASSERT(offsetof(kp_arm32_hook_fargs8_t, args) == 80,
                    "fargs8 arguments offset changed");
KP_ARM32_ABI_ASSERT(sizeof(kp_arm32_hook_fargs8_t) == 144,
                    "fargs8 size changed");
KP_ARM32_ABI_ASSERT(offsetof(kp_arm32_hook_fargs12_t, args) == 80,
                    "fargs12 arguments offset changed");
KP_ARM32_ABI_ASSERT(sizeof(kp_arm32_hook_fargs12_t) == 176,
                    "fargs12 size changed");

KP_ARM32_ABI_ASSERT(offsetof(kp_arm32_hook_chain_t, states) == 20,
                    "inline chain state offset changed");
KP_ARM32_ABI_ASSERT(sizeof(kp_arm32_hook_chain_t) == 276,
                    "inline chain layout changed");
KP_ARM32_ABI_ASSERT(offsetof(kp_arm32_fp_hook_chain_t, states) == 16,
                    "function-pointer chain state offset changed");
KP_ARM32_ABI_ASSERT(sizeof(kp_arm32_fp_hook_chain_t) == 528,
                    "function-pointer chain layout changed");

#undef KP_ARM32_ABI_ASSERT
#endif
