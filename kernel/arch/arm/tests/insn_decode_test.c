#include <assert.h>
#include <stdint.h>
#include "insn.h"

int main(void)
{
    struct arm32_insn_info d;
    const uint8_t a32_b[] = {0x01,0x00,0x00,0xea};
    const uint8_t a32_bl[] = {0xfe,0xff,0xff,0xeb};
    const uint8_t a32_blx[] = {0x00,0x00,0x00,0xfa};
    const uint8_t a32_adr[] = {0x04,0x00,0x8f,0xe2}; /* add r0, pc, #4 */
    const uint8_t a32_pc_reg[] = {0x01,0x00,0x8f,0xe0}; /* add r0, pc, r1 */
    const uint8_t t16_b[] = {0x01,0xe0};
    const uint8_t t16_beq[] = {0x01,0xd0};
    const uint8_t t16_ldr[] = {0x00,0x48};
    const uint8_t t16_cbz[] = {0x00,0xb1}; /* cbz r0, target */
    const uint8_t t16_add_pc[] = {0x78,0x44}; /* add r0, pc */
    const uint8_t tbw[] = {0x00,0xf0,0x00,0xb8}; /* b.w +0 */
    const uint8_t tbeqw[] = {0x00,0xf0,0x00,0x80}; /* beq.w +0 */
    const uint8_t tbl[] = {0x00,0xf0,0x00,0xf8}; /* bl, deliberately unsupported */
    const uint8_t a32_block[] = {
        0xff,0xff,0xff,0xea, 0x00,0x00,0xa0,0xe1
    };
    const uint8_t thumb_block[] = {
        0x00,0xe0, 0x00,0xbf, 0x00,0xbf
    };
    uint8_t relocated[32], relocated_len = 0;
    uint32_t block_len = 0;

    assert(arm32_decode_branch(0x1000, ARM32_INSN_ARM, a32_b, &d) == ARM32_INSN_OK);
    assert(d.length == 4 && d.kind == ARM32_BRANCH_B && d.target == 0x100c);
    assert(arm32_decode_branch(0x1000, ARM32_INSN_ARM, a32_bl, &d) == ARM32_INSN_OK);
    assert(arm32_decode_branch(0x1000, ARM32_INSN_ARM, a32_blx, &d) ==
           ARM32_INSN_PC_RELATIVE_UNSUPPORTED);
    assert(arm32_decode_branch(0x1000, ARM32_INSN_ARM, a32_adr, &d) ==
           ARM32_INSN_PC_RELATIVE_UNSUPPORTED);
    assert(arm32_decode_branch(0x1000, ARM32_INSN_ARM, a32_pc_reg, &d) ==
           ARM32_INSN_PC_RELATIVE_UNSUPPORTED);
    assert(arm32_decode_branch(0x2000, ARM32_INSN_THUMB, t16_b, &d) == ARM32_INSN_OK);
    assert(d.length == 2 && d.target == 0x2007);
    assert(arm32_decode_branch(0x2000, ARM32_INSN_THUMB, t16_beq, &d) == ARM32_INSN_OK);
    assert(d.kind == ARM32_BRANCH_CONDITIONAL && d.condition == 0 && d.target == 0x2007);
    assert(arm32_decode_branch(0x2000, ARM32_INSN_THUMB, t16_ldr, &d) ==
           ARM32_INSN_PC_RELATIVE_UNSUPPORTED);
    assert(arm32_decode_branch(0x2000, ARM32_INSN_THUMB, t16_cbz, &d) ==
           ARM32_INSN_PC_RELATIVE_UNSUPPORTED);
    assert(arm32_decode_branch(0x2000, ARM32_INSN_THUMB, t16_add_pc, &d) ==
           ARM32_INSN_PC_RELATIVE_UNSUPPORTED);

    assert(arm32_decode_branch(0x4000, ARM32_INSN_THUMB, tbw, &d) == ARM32_INSN_OK);
    assert(d.length == 4 && d.kind == ARM32_BRANCH_B && d.target == 0x4005);
    assert(arm32_decode_branch(0x4000, ARM32_INSN_THUMB, tbeqw, &d) == ARM32_INSN_OK);
    assert(d.length == 4 && d.kind == ARM32_BRANCH_CONDITIONAL &&
           d.condition == 0 && d.target == 0x4005);
    assert(arm32_decode_branch(0x4000, ARM32_INSN_THUMB, tbl, &d) ==
           ARM32_INSN_PC_RELATIVE_UNSUPPORTED);

    /* A branch whose architectural PC/target wraps 32-bit VA space is invalid. */
    assert(arm32_decode_branch(0xfffffff8u, ARM32_INSN_ARM,
           a32_b, &d) == ARM32_INSN_INVALID);
    assert(arm32_decode_branch(0xfffffffcu, ARM32_INSN_THUMB,
           t16_b, &d) == ARM32_INSN_INVALID);
    assert(d.length == 0 && d.kind == ARM32_BRANCH_NONE && d.target == 0);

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

    /* Thumb-2 wide branch relocation preserves width and re-encodes displacement. */
    assert(arm32_relocate_branch(0x4000, 0x5000, 0, 0, ARM32_INSN_THUMB,
           tbw, relocated, sizeof(relocated), &relocated_len) == ARM32_INSN_OK);
    assert(relocated_len == 4);
    assert(arm32_decode_branch(0x5000, ARM32_INSN_THUMB, relocated, &d) == ARM32_INSN_OK);
    assert(d.target == 0x4005);
    assert(arm32_relocate_branch(0x4000, 0x5000, 0, 0, ARM32_INSN_THUMB,
           tbeqw, relocated, sizeof(relocated), &relocated_len) == ARM32_INSN_OK);
    assert(relocated_len == 4);
    assert(arm32_decode_branch(0x5000, ARM32_INSN_THUMB, relocated, &d) == ARM32_INSN_OK);
    assert(d.kind == ARM32_BRANCH_CONDITIONAL && d.condition == 0 && d.target == 0x4005);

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
    assert(arm32_relocate_branch(0x1000, 0xfffffffcU, 0, 0, ARM32_INSN_ARM,
           a32_b, relocated, sizeof(relocated), &relocated_len) == ARM32_INSN_INVALID);
    assert(arm32_relocate_branch(0x2000, 0xfffffffeU, 0, 0, ARM32_INSN_THUMB,
           t16_b, relocated, sizeof(relocated), &relocated_len) == ARM32_INSN_INVALID);

    assert(arm32_relocate_block(0x1000, 0x3000, ARM32_INSN_ARM,
           a32_block, sizeof(a32_block), relocated, sizeof(relocated),
           &block_len) == ARM32_INSN_OK);
    assert(block_len == sizeof(a32_block));
    assert(arm32_relocate_block(0x2000, 0x5000, ARM32_INSN_THUMB,
           thumb_block, sizeof(thumb_block), relocated, sizeof(relocated),
           &block_len) == ARM32_INSN_OK);
    assert(block_len == sizeof(thumb_block));
    assert(arm32_relocate_block(0x1000, 0x3000, ARM32_INSN_ARM,
           a32_block, 6, relocated, sizeof(relocated), &block_len) ==
           ARM32_INSN_INVALID);

    {
        const uint8_t late_failure[] = {
            0x00,0x00,0xa0,0xe1, 0x00,0x00,0x00,0xea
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
