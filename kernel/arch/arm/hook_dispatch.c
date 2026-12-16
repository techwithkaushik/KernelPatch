/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "hook_dispatch.h"

static uint32_t bounded_count(uint32_t count, uint32_t maximum)
{
    return count < maximum ? count : maximum;
}

static void dispatch_one(volatile uint32_t *states,
                         const uint32_t *callbacks,
                         const uint32_t *udata,
                         uint32_t index, void *fargs)
{
    uint32_t state = __atomic_load_n(&states[index], __ATOMIC_ACQUIRE);
    uint32_t callback, user_data;
    kp_arm32_hook_callback_t fn;

    if (state != KP_ARM32_CHAIN_READY)
        return;

    callback = __atomic_load_n(&callbacks[index], __ATOMIC_RELAXED);
    user_data = __atomic_load_n(&udata[index], __ATOMIC_RELAXED);
    if (!callback)
        return;

    /*
     * AAPCS32 function pointers are 32-bit. Preserve bit[0] because it
     * carries the Thumb-state tag on interworking targets.
     */
    fn = (kp_arm32_hook_callback_t)(uintptr_t)callback;
    fn(fargs, (void *)(uintptr_t)user_data);
}

static uint32_t dispatch_forward(volatile uint32_t *states,
                                 const uint32_t *callbacks,
                                 const uint32_t *udata,
                                 uint32_t count, uint32_t maximum,
                                 void *fargs)
{
    uint32_t i, called = 0;
    count = bounded_count(count, maximum);
    for (i = 0; i < count; ++i) {
        uint32_t before = __atomic_load_n(&states[i], __ATOMIC_ACQUIRE);
        dispatch_one(states, callbacks, udata, i, fargs);
        if (before == KP_ARM32_CHAIN_READY &&
            __atomic_load_n(&callbacks[i], __ATOMIC_RELAXED))
            ++called;
    }
    return called;
}

static uint32_t dispatch_reverse(volatile uint32_t *states,
                                 const uint32_t *callbacks,
                                 const uint32_t *udata,
                                 uint32_t count, uint32_t maximum,
                                 void *fargs)
{
    uint32_t called = 0;
    count = bounded_count(count, maximum);
    while (count) {
        uint32_t i = --count;
        uint32_t before = __atomic_load_n(&states[i], __ATOMIC_ACQUIRE);
        dispatch_one(states, callbacks, udata, i, fargs);
        if (before == KP_ARM32_CHAIN_READY &&
            __atomic_load_n(&callbacks[i], __ATOMIC_RELAXED))
            ++called;
    }
    return called;
}

uint32_t kp_arm32_hook_dispatch_before(kp_arm32_hook_chain_t *chain,
                                       void *fargs)
{
    if (!chain || !fargs)
        return 0;
    return dispatch_forward(chain->states, chain->befores, chain->udata,
                            chain->max_items, KP_ARM32_HOOK_CHAIN_SLOTS, fargs);
}

uint32_t kp_arm32_hook_dispatch_after(kp_arm32_hook_chain_t *chain,
                                      void *fargs)
{
    if (!chain || !fargs)
        return 0;
    return dispatch_reverse(chain->states, chain->afters, chain->udata,
                            chain->max_items, KP_ARM32_HOOK_CHAIN_SLOTS, fargs);
}

uint32_t kp_arm32_fp_hook_dispatch_before(kp_arm32_fp_hook_chain_t *chain,
                                          void *fargs)
{
    if (!chain || !fargs)
        return 0;
    return dispatch_forward(chain->states, chain->befores, chain->udata,
                            chain->max_items, KP_ARM32_FP_HOOK_CHAIN_SLOTS, fargs);
}

uint32_t kp_arm32_fp_hook_dispatch_after(kp_arm32_fp_hook_chain_t *chain,
                                         void *fargs)
{
    if (!chain || !fargs)
        return 0;
    return dispatch_reverse(chain->states, chain->afters, chain->udata,
                            chain->max_items, KP_ARM32_FP_HOOK_CHAIN_SLOTS, fargs);
}
