/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include "hook_abi.h"

int main(void)
{
    kp_arm32_hook_frame_t frame = {0};
    kp_arm32_hook_chain_t chain = {0};
    kp_arm32_fp_hook_chain_t fp_chain = {0};

    frame.args_r0_r3[KP_ARM32_HOOK_R0] = 0x11223344u;
    frame.args_r0_r3[KP_ARM32_HOOK_R3] = 0xaabbccddu;
    frame.stack_args = 0x81000000u;
    frame.return_r0 = 0x55667788u;
    frame.return_r1 = 0x12345678u;
    assert(frame.args_r0_r3[0] == 0x11223344u);
    assert(frame.args_r0_r3[3] == 0xaabbccddu);
    assert(frame.stack_args == 0x81000000u);
    assert(frame.return_r0 == 0x55667788u);
    assert(frame.return_r1 == 0x12345678u);

    chain.origin = 0x80001000u;
    chain.replacement = 0x80002000u;
    chain.item_states[KP_ARM32_HOOK_CHAIN_SLOTS - 1] = 1;
    assert(chain.origin == 0x80001000u);
    assert(chain.item_states[15] == 1);

    fp_chain.slot_address = 0x80003000u;
    fp_chain.origin_value = 0x80004001u; /* preserve Thumb state bit */
    assert(fp_chain.slot_address == 0x80003000u);
    assert(fp_chain.origin_value == 0x80004001u);
    return 0;
}
