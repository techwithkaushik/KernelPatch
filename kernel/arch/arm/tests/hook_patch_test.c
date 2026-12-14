#include <assert.h>
#include <stdint.h>
#include "insn.h"

int main(void)
{
    uint8_t patch[16] = {0};
    uint32_t length = 0;

    /* A32 absolute redirect preserves the target's state bit in the literal. */
    assert(arm32_make_entry_patch(0x1000, 0x81234561u, ARM32_INSN_ARM,
           patch, sizeof(patch), &length) == ARM32_INSN_OK);
    assert(length == 8);
    assert(patch[0] == 0x04 && patch[1] == 0xf0 &&
           patch[2] == 0x1f && patch[3] == 0xe5);
    assert(patch[4] == 0x61 && patch[5] == 0x45 &&
           patch[6] == 0x23 && patch[7] == 0x81);

    /* Aligned Thumb entry: LDR.W PC,[PC,#0] followed by its literal. */
    assert(arm32_make_entry_patch(0x2000, 0x90001001u, ARM32_INSN_THUMB,
           patch, sizeof(patch), &length) == ARM32_INSN_OK);
    assert(length == 8);
    assert(patch[0] == 0xdf && patch[1] == 0xf8 &&
           patch[2] == 0x00 && patch[3] == 0xf0);
    assert(patch[4] == 0x01 && patch[5] == 0x10 &&
           patch[6] == 0x00 && patch[7] == 0x90);

    /* 2-mod-4 Thumb entry: literal is word-aligned after a 16-bit NOP. */
    assert(arm32_make_entry_patch(0x2002, 0x90001001u, ARM32_INSN_THUMB,
           patch, sizeof(patch), &length) == ARM32_INSN_OK);
    assert(length == 10);
    assert(patch[0] == 0xdf && patch[1] == 0xf8 &&
           patch[2] == 0x04 && patch[3] == 0xf0);
    assert(patch[4] == 0x00 && patch[5] == 0xbf);
    assert(patch[6] == 0x01 && patch[7] == 0x10 &&
           patch[8] == 0x00 && patch[9] == 0x90);

    assert(arm32_make_entry_patch(0x1000, 0x80000000u, ARM32_INSN_ARM,
           patch, 7, &length) == ARM32_INSN_NO_SPACE);
    assert(arm32_make_entry_patch(0x1002, 0x80000000u, ARM32_INSN_ARM,
           patch, sizeof(patch), &length) == ARM32_INSN_INVALID);
    assert(arm32_make_entry_patch(0x2000, 0, ARM32_INSN_THUMB,
           patch, sizeof(patch), &length) == ARM32_INSN_INVALID);
    return 0;
}
