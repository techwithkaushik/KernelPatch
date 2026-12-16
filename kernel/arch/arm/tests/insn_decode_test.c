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
    const uint8_t a32_block[] = {
        0xff,0xff,0xff,0xea, /* b to the next instruction at +4 */
        0x00,0x00,0xa0,0xe1  /* mov r0, r0 */
    };
    const uint8_t thumb_block[] = {
        0x00,0xe0, /* b to instruction at +4 */
        0x00,0xbf, /* nop */
        0x00,0xbf  /* nop */
    };
    uint8_t relocated[16], relocated_len = 0;
    uint32_t block_len = 0;

    assert(arm32_decode_branch(0x1000, ARM32_INSN_ARM, a32_b, &d) == ARM32_INSN_OK);
    assert(d.length == 4 && d.kind == ARM32_BRANCH_B && d.target == 0x100c);
    assert(arm32_decode_branch(0x1000, ARM32_INSN_ARM, a32_bl, &d) == ARM32_INSN_OK);
    assert(arm32_decode_branch(0x1000, ARM32_INSN_ARM, a32_blx, &d) ==
           ARM32_INSN_PC_RELATIVE_UNSUPPORTED);
    assert(arm32_decode_branch(0x2000, ARM32_INSN_THUMB, t16_b, &d) == ARM32_INSN_OK);
    assert(d.length == 2 && d.target == 0x2007);
    assert(arm32_decode_branch(0x2000, ARM32_INSN_THUMB, t16_beq, &d) == ARM32_INSN_OK);
    assert(d.kind == ARM32_BRANCH_CONDITIONAL && d.condition == 0 && d.target == 0x2007);
    assert(arm32_decode_branch(0x2000, ARM32_INSN_THUMB, t16_ldr, &d) ==
           ARM32_INSN_PC_RELATIVE_UNSUPPORTED);

    /* Invalid input must not leave a stale decoded instruction behind. */
    d.length = 9; d.kind = ARM32_BRANCH_BL; d.target = 0x12345678u;
    assert(arm32_decode_branch(0x1000, ARM32_INSN_ARM, NULL, &d) ==
           ARM32_INSN_INVALID);
    assert(d.length == 0 && d.kind == ARM32_BRANCH_NONE && d.target == 0);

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
    relocated_len = 0xff;
    assert(arm32_relocate_branch(0x1000, 0x3000, 0, 0, ARM32_INSN_ARM,
           NULL, relocated, sizeof(relocated), &relocated_len) == ARM32_INSN_INVALID);
    assert(relocated_len == 0);
    assert(arm32_relocate_branch(0x1000, 0xfffffffcu, 0, 0, ARM32_INSN_ARM,
           a32_b, relocated, sizeof(relocated), &relocated_len) == ARM32_INSN_INVALID);
    assert(relocated_len == 0);
    assert(arm32_relocate_branch(0x2000, 0xfffffffeu, 0, 0, ARM32_INSN_THUMB,
           t16_b, relocated, sizeof(relocated), &relocated_len) == ARM32_INSN_INVALID);
    assert(relocated_len == 0);

    /* Internal branch targets are remapped to the corresponding relocated
     * instruction, while ordinary instructions are copied byte-for-byte. */
    assert(arm32_relocate_block(0x1000, 0x3000, ARM32_INSN_ARM,
           a32_block, sizeof(a32_block), relocated, sizeof(relocated),
           &block_len) == ARM32_INSN_OK);
    assert(block_len == sizeof(a32_block));
    assert(relocated[0] == a32_block[0] && relocated[1] == a32_block[1] &&
           relocated[2] == a32_block[2] && relocated[3] == a32_block[3]);
    assert(relocated[4] == a32_block[4] && relocated[5] == a32_block[5] &&
           relocated[6] == a32_block[6] && relocated[7] == a32_block[7]);

    assert(arm32_relocate_block(0x2000, 0x5000, ARM32_INSN_THUMB,
           thumb_block, sizeof(thumb_block), relocated, sizeof(relocated),
           &block_len) == ARM32_INSN_OK);
    assert(block_len == sizeof(thumb_block));
    assert(relocated[0] == 0x00 && relocated[1] == 0xe0);
    assert(relocated[2] == 0x00 && relocated[3] == 0xbf);

    assert(arm32_relocate_block(0x1000, 0x3000, ARM32_INSN_ARM,
           a32_block, sizeof(a32_block), relocated, 4, &block_len) ==
           ARM32_INSN_NO_SPACE);
    assert(arm32_relocate_block(0x1000, 0x3000, ARM32_INSN_ARM,
           a32_block, 6, relocated, sizeof(relocated), &block_len) ==
           ARM32_INSN_INVALID);

    /* A late branch failure must not publish a partially relocated block. */
    {
        const uint8_t late_failure[] = {
            0x00,0x00,0xa0,0xe1, /* ordinary instruction, would copy first */
            0x00,0x00,0x00,0xea  /* branch out of range from relocated address */
        };
        uint8_t untouched[8];
        unsigned int i;
        for (i = 0; i < sizeof(untouched); i++) untouched[i] = 0xa5;
        block_len = 0xfeedu;
        assert(arm32_relocate_block(0x1000, 0x90000000u, ARM32_INSN_ARM,
               late_failure, sizeof(late_failure), untouched, sizeof(untouched),
               &block_len) == ARM32_INSN_BRANCH_OUT_OF_RANGE);
        assert(block_len == 0);
        for (i = 0; i < sizeof(untouched); i++) assert(untouched[i] == 0xa5);
    }
    block_len = 0xfeedu;
    assert(arm32_relocate_block(0x1000, 0x3000, ARM32_INSN_ARM,
           NULL, sizeof(a32_block), relocated, sizeof(relocated), &block_len) ==
           ARM32_INSN_INVALID);
    assert(block_len == 0);
    return 0;
}
