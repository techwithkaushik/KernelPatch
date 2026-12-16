/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include "hook_abi.h"
#include "hook_dispatch.h"

int main(void)
{
    kp_arm32_hook_chain_t chain = {0};
    kp_arm32_fp_hook_chain_t fp_chain = {0};
    kp_arm32_hook_frame_t frame = {0};
    kp_arm32_hook_fargs12_t args = {0};

    assert(kp_arm32_hook_dispatch_before(&chain, &frame) == 0);
    assert(kp_arm32_hook_dispatch_after(&chain, &frame) == 0);
    assert(kp_arm32_fp_hook_dispatch_before(&fp_chain, &frame) == 0);
    assert(kp_arm32_fp_hook_dispatch_after(&fp_chain, &frame) == 0);

    chain.max_items = UINT32_MAX;
    fp_chain.max_items = UINT32_MAX;
    assert(kp_arm32_hook_dispatch_before(&chain, &frame) == 0);
    assert(kp_arm32_fp_hook_dispatch_after(&fp_chain, &frame) == 0);

    frame.args_r0_r3[KP_ARM32_HOOK_R0] = 0x11223344u;
    frame.args_r0_r3[KP_ARM32_HOOK_R3] = 0xaabbccddu;
    frame.stack_args = 0x81000000u;
    frame.return_value = 0x123456789abcdef0ull;
    assert(frame.args_r0_r3[0] == 0x11223344u);
    assert(frame.args_r0_r3[3] == 0xaabbccddu);
    assert(frame.stack_args == 0x81000000u);
    assert(frame.return_value == 0x123456789abcdef0ull);

    args.chain = 0x80001000u;
    args.args[0] = 0x1122334455667788ull;
    args.args[11] = 0x8877665544332211ull;
    args.ret = 0xaabbccddeeff0011ull;
    assert(args.chain == 0x80001000u);
    assert(args.args[0] == 0x1122334455667788ull);
    assert(args.args[11] == 0x8877665544332211ull);
    assert(args.ret == 0xaabbccddeeff0011ull);
    return 0;
}
