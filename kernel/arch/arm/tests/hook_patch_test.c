#include <assert.h>
#include <stdint.h>
#include "insn.h"

int main(void)
{
    uint8_t patch[32] = {0};
    uint32_t length = 0;

    assert(arm32_make_entry_patch(0x1000, 0x81234560u, ARM32_INSN_ARM,
           patch, sizeof(patch), &length) == ARM32_INSN_OK);
    assert(length == 8);
    assert(patch[0] == 0x04 && patch[1] == 0xf0 &&
           patch[2] == 0x1f && patch[3] == 0xe5);
    assert(patch[4] == 0x60 && patch[5] == 0x45 &&
           patch[6] == 0x23 && patch[7] == 0x81);

    assert(arm32_make_entry_patch(0x2000, 0x90001001u, ARM32_INSN_THUMB,
           patch, sizeof(patch), &length) == ARM32_INSN_OK);

    /* Reject a state-mismatched target before touching the output buffer. */
    {
        unsigned int i;
        for (i = 0; i < sizeof(patch); i++) patch[i] = 0x5a;
        length = 0xfeedu;
        assert(arm32_make_entry_patch(0x1000, 0x80000001u, ARM32_INSN_ARM,
               patch, sizeof(patch), &length) == ARM32_INSN_INVALID);
        assert(length == 0);
        for (i = 0; i < sizeof(patch); i++) assert(patch[i] == 0x5a);
        assert(arm32_make_entry_patch(0x2000, 0x90001000u, ARM32_INSN_THUMB,
               patch, sizeof(patch), &length) == ARM32_INSN_INVALID);
        assert(length == 0);
        for (i = 0; i < sizeof(patch); i++) assert(patch[i] == 0x5a);
    }
    /* The rejected calls above intentionally clear length; rebuild the
     * valid Thumb patch before checking its bytes. */
    assert(arm32_make_entry_patch(0x2000, 0x90001001u, ARM32_INSN_THUMB,
           patch, sizeof(patch), &length) == ARM32_INSN_OK);
    assert(length == 8);
    assert(patch[0] == 0xdf && patch[1] == 0xf8 &&
           patch[2] == 0x00 && patch[3] == 0xf0);
    assert(patch[4] == 0x01 && patch[5] == 0x10 &&
           patch[6] == 0x00 && patch[7] == 0x90);

    assert(arm32_make_entry_patch(0x2002, 0x90001001u, ARM32_INSN_THUMB,
           patch, sizeof(patch), &length) == ARM32_INSN_OK);
    assert(length == 10);
    assert(patch[0] == 0xdf && patch[1] == 0xf8 &&
           patch[2] == 0x04 && patch[3] == 0xf0);
    assert(patch[4] == 0x00 && patch[5] == 0xbf);
    assert(patch[6] == 0x01 && patch[7] == 0x10 &&
           patch[8] == 0x00 && patch[9] == 0x90);

    /* A32 trampoline relocates 8 bytes and jumps back to original + 8. */
    {
        const uint8_t a32[] = {
            0x00,0x00,0xa0,0xe1, /* mov r0,r0 */
            0x00,0x00,0xa0,0xe1  /* mov r0,r0 */
        };
        assert(arm32_build_trampoline(0x1000, 0x3000, ARM32_INSN_ARM,
               a32, sizeof(a32), patch, sizeof(patch), &length) == ARM32_INSN_OK);
        assert(length == 16);
        assert(patch[0] == a32[0] && patch[7] == a32[7]);
        assert(patch[8] == 0x04 && patch[9] == 0xf0 &&
               patch[10] == 0x1f && patch[11] == 0xe5);
        assert(patch[12] == 0x08 && patch[13] == 0x10 &&
               patch[14] == 0x00 && patch[15] == 0x00);
    }

    /* Thumb trampoline's return target keeps the Thumb state bit. */
    {
        const uint8_t thumb[] = {
            0x00,0xbf, 0x00,0xbf, 0x00,0xbf, 0x00,0xbf
        };
        assert(arm32_build_trampoline(0x2000, 0x4000, ARM32_INSN_THUMB,
               thumb, sizeof(thumb), patch, sizeof(patch), &length) == ARM32_INSN_OK);
        assert(length == 16);
        assert(patch[8] == 0xdf && patch[9] == 0xf8);
        assert(patch[12] == 0x09 && patch[13] == 0x20 &&
               patch[14] == 0x00 && patch[15] == 0x00);
    }

    assert(arm32_make_entry_patch(0x1000, 0x80000000u, ARM32_INSN_ARM,
           patch, 7, &length) == ARM32_INSN_NO_SPACE);
    assert(arm32_make_entry_patch(0x1002, 0x80000000u, ARM32_INSN_ARM,
           patch, sizeof(patch), &length) == ARM32_INSN_INVALID);
    assert(arm32_make_entry_patch(0x2000, 0, ARM32_INSN_THUMB,
           patch, sizeof(patch), &length) == ARM32_INSN_INVALID);

    length = 0xfeedu;
    assert(arm32_make_entry_patch(0x1000, 0, ARM32_INSN_ARM,
           patch, sizeof(patch), &length) == ARM32_INSN_INVALID);
    assert(length == 0);

    /* A short caller buffer must not receive a partial trampoline. */
    {
        const uint8_t a32[] = {
            0x00,0x00,0xa0,0xe1, 0x00,0x00,0xa0,0xe1
        };
        unsigned int i;
        for (i = 0; i < sizeof(patch); i++) patch[i] = 0xa5;
        length = 0xfeedu;
        assert(arm32_build_trampoline(0x1000, 0x3000, ARM32_INSN_ARM,
               a32, sizeof(a32), patch, 15, &length) == ARM32_INSN_NO_SPACE);
        assert(length == 0);
        for (i = 0; i < sizeof(patch); i++) assert(patch[i] == 0xa5);
    }
    length = 0xfeedu;
    assert(arm32_build_trampoline(0x1000, 0x3000, ARM32_INSN_ARM,
           NULL, 8, patch, sizeof(patch), &length) == ARM32_INSN_INVALID);
    assert(length == 0);
    return 0;
}
