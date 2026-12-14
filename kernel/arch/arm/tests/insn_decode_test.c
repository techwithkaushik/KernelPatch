#include <assert.h>
#include <stdint.h>
#include "insn.h"

int main(void)
{
    struct arm32_insn_info d;
    const uint8_t a32_b[] = {0x01,0x00,0x00,0xea}; /* b +4 */
    const uint8_t a32_bl[] = {0xfe,0xff,0xff,0xeb}; /* bl -8 */
    const uint8_t a32_blx[] = {0x00,0x00,0x00,0xfa}; /* blx immediate */
    const uint8_t t16_b[] = {0x01,0xe0}; /* b +2 */
    const uint8_t t16_beq[] = {0x01,0xd0}; /* beq +2 */
    const uint8_t t16_ldr[] = {0x00,0x48};
    uint8_t relocated[4], relocated_len = 0;

    assert(arm32_decode_branch(0x1000, ARM32_INSN_ARM, a32_b, &d) == ARM32_INSN_OK);
    assert(d.length == 4 && d.kind == ARM32_BRANCH_B && d.target == 0x100c);
    assert(arm32_decode_branch(0x1000, ARM32_INSN_ARM, a32_bl, &d) == ARM32_INSN_OK);
    assert(arm32_decode_branch(0x1000, ARM32_INSN_ARM, a32_blx, &d) ==
           ARM32_INSN_PC_RELATIVE_UNSUPPORTED);
    assert(d.kind == ARM32_BRANCH_BL && d.target == 0x1000);
    assert(arm32_decode_branch(0x2000, ARM32_INSN_THUMB, t16_b, &d) == ARM32_INSN_OK);
    assert(d.length == 2 && d.target == 0x2007);
    assert(arm32_decode_branch(0x2000, ARM32_INSN_THUMB, t16_beq, &d) == ARM32_INSN_OK);
    assert(d.kind == ARM32_BRANCH_CONDITIONAL && d.condition == 0 && d.target == 0x2007);
    assert(arm32_decode_branch(0x2000, ARM32_INSN_THUMB, t16_ldr, &d) ==
           ARM32_INSN_PC_RELATIVE_UNSUPPORTED);
    assert(arm32_relocate_branch(0x1000, 0x3000, 0, 0, ARM32_INSN_ARM,
           a32_b, relocated, sizeof(relocated), &relocated_len) == ARM32_INSN_OK);
    assert(relocated_len == 4 && relocated[0] == 0x01 && relocated[1] == 0xf8 &&
           relocated[2] == 0xff && relocated[3] == 0xea);

    assert(arm32_relocate_branch(0x2000, 0x2100, 0, 0, ARM32_INSN_THUMB,
           t16_b, relocated, sizeof(relocated), &relocated_len) == ARM32_INSN_OK);
    assert(relocated_len == 2 && relocated[0] == 0x81 && relocated[1] == 0xe7);

    assert(arm32_relocate_branch(0x1000, 0x3000, 0x1000, 0x1010,
           ARM32_INSN_ARM, a32_b, relocated, sizeof(relocated), &relocated_len) ==
           ARM32_INSN_BRANCH_IN_STOLEN_RANGE);

    assert(arm32_relocate_branch(0x2000, 0x5000, 0, 0, ARM32_INSN_THUMB,
           t16_beq, relocated, sizeof(relocated), &relocated_len) ==
           ARM32_INSN_BRANCH_OUT_OF_RANGE);
    return 0;
}
