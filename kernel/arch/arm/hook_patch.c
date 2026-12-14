/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "insn.h"

static void write_le16(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static void write_le32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
    p[2] = (uint8_t)(value >> 16);
    p[3] = (uint8_t)(value >> 24);
}

/*
 * Build an interworking-safe absolute entry redirect.
 *
 * A32:     ldr pc, [pc, #-4] ; .word target   (8 bytes)
 * Thumb:   ldr.w pc, [pc, #imm]              (8 or 10 bytes)
 *
 * The target literal is a function pointer: bit 0 selects ARM/Thumb state.
 * The caller must decode whole instructions until at least *patch_length
 * bytes can be safely replaced, relocate those instructions, append a
 * jump-back, and only then install the patch. This helper does none of that.
 */
int arm32_make_entry_patch(uint32_t site_address, uint32_t target_address,
                           enum arm32_instruction_set isa,
                           uint8_t *output, uint32_t output_capacity,
                           uint32_t *patch_length)
{
    uint32_t length;

    if (!output || !patch_length || !target_address || (site_address & 1u))
        return ARM32_INSN_INVALID;
    *patch_length = 0;

    if (isa == ARM32_INSN_ARM) {
        if (site_address & 3u)
            return ARM32_INSN_INVALID;
        length = 8;
        if (output_capacity < length)
            return ARM32_INSN_NO_SPACE;

        write_le32(output, 0xe51ff004u); /* ldr pc, [pc, #-4] */
        write_le32(output + 4, target_address);
    } else if (isa == ARM32_INSN_THUMB) {
        /*
         * Thumb literal PC is Align(site + 4, 4). If the entry is 2 mod 4,
         * put a 16-bit NOP before the aligned literal and use imm=4.
         */
        uint16_t imm = (site_address & 2u) ? 4u : 0u;
        length = (site_address & 2u) ? 10u : 8u;
        if (output_capacity < length)
            return ARM32_INSN_NO_SPACE;

        write_le16(output, 0xf8dfu);       /* LDR.W (literal), Rt=PC */
        write_le16(output + 2, (uint16_t)(0xf000u | imm));
        if (imm) {
            write_le16(output + 4, 0xbf00u); /* NOP: align literal to word */
            write_le32(output + 6, target_address);
        } else {
            write_le32(output + 4, target_address);
        }
    } else {
        return ARM32_INSN_INVALID;
    }

    *patch_length = length;
    return ARM32_INSN_OK;
}
