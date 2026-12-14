#include <assert.h>
#include <stdint.h>
#include "insn.h"

int main(void)
{
    struct arm32_insn_info d;
    const uint8_t a32_b[] = {0x01,0x00,0x00,0xea}; /* b +4 */
    const uint8_t a32_bl[] = {0xfe,0xff,0xff,0xeb}; /* bl -8 */
    const uint8_t t16_b[] = {0x01,0xe0}; /* b +2 */
    const uint8_t t16_beq[] = {0x01,0xd0}; /* beq +2 */
    const uint8_t t16_ldr[] = {0x00,0x48};

    assert(arm32_decode_branch(0x1000, ARM32_INSN_ARM, a32_b, &d) == ARM32_INSN_OK);
    assert(d.length == 4 && d.kind == ARM32_BRANCH_B && d.target == 0x100c);
    assert(arm32_decode_branch(0x1000, ARM32_INSN_ARM, a32_bl, &d) == ARM32_INSN_OK);
    assert(d.kind == ARM32_BRANCH_BL && d.target == 0x1000);
    assert(arm32_decode_branch(0x2000, ARM32_INSN_THUMB, t16_b, &d) == ARM32_INSN_OK);
    assert(d.length == 2 && d.target == 0x2007);
    assert(arm32_decode_branch(0x2000, ARM32_INSN_THUMB, t16_beq, &d) == ARM32_INSN_OK);
    assert(d.kind == ARM32_BRANCH_CONDITIONAL && d.condition == 0 && d.target == 0x2007);
    assert(arm32_decode_branch(0x2000, ARM32_INSN_THUMB, t16_ldr, &d) ==
           ARM32_INSN_PC_RELATIVE_UNSUPPORTED);
    return 0;
}
