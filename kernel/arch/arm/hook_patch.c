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

int arm32_make_entry_patch(uint32_t site_address, uint32_t target_address,
                           enum arm32_instruction_set isa,
                           uint8_t *output, uint32_t output_capacity,
                           uint32_t *patch_length)
{
    uint32_t length;

    if (!patch_length)
        return ARM32_INSN_INVALID;
    *patch_length = 0;
    if (!output || !target_address || (site_address & 1u))
        return ARM32_INSN_INVALID;

    if (isa == ARM32_INSN_ARM) {
        /* A32 targets must remain in ARM state and be word aligned. */
        if ((site_address & 3u) || (target_address & 3u))
            return ARM32_INSN_INVALID;
        length = 8;
        if (output_capacity < length)
            return ARM32_INSN_NO_SPACE;
        write_le32(output, 0xe51ff004u); /* ldr pc, [pc, #-4] */
        write_le32(output + 4, target_address);
    } else if (isa == ARM32_INSN_THUMB) {
        /* LDR-to-PC interworks using bit[0]; require an explicit Thumb target. */
        if (!(target_address & 1u))
            return ARM32_INSN_INVALID;
        uint16_t imm = (site_address & 2u) ? 4u : 0u;
        length = (site_address & 2u) ? 10u : 8u;
        if (output_capacity < length)
            return ARM32_INSN_NO_SPACE;
        write_le16(output, 0xf8dfu); /* ldr.w pc, [pc, #imm] */
        write_le16(output + 2, (uint16_t)(0xf000u | imm));
        if (imm) {
            write_le16(output + 4, 0xbf00u); /* nop, aligns literal */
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

int arm32_build_trampoline(uint32_t original_address, uint32_t destination_address,
                           enum arm32_instruction_set isa,
                           const uint8_t *input, uint32_t input_length,
                           uint8_t *output, uint32_t output_capacity,
                           uint32_t *output_length)
{
    uint8_t patch_probe[16];
    uint8_t staged[ARM32_RELOC_MAX_INSNS * 4u + 16u];
    uint32_t required_patch = 0, relocated_length = 0, jump_length = 0;
    uint32_t resume_address;
    int rc;

    if (!output_length)
        return ARM32_INSN_INVALID;
    *output_length = 0;
    if (!input || !output || input_length == 0)
        return ARM32_INSN_INVALID;

    if (original_address > 0xFFFFFFFFu - input_length ||
        destination_address > 0xFFFFFFFFu - input_length)
        return ARM32_INSN_INVALID;

    rc = arm32_make_entry_patch(original_address,
                                isa == ARM32_INSN_THUMB ? 3u : 4u,
                                isa, patch_probe, sizeof(patch_probe),
                                &required_patch);
    if (rc != ARM32_INSN_OK)
        return rc;
    if (input_length < required_patch)
        return ARM32_INSN_INVALID;

    /* Relocation is bounded and never expands instructions. */
    rc = arm32_relocate_block(original_address, destination_address, isa,
                              input, input_length, staged, (uint32_t)sizeof(staged),
                              &relocated_length);
    if (rc != ARM32_INSN_OK)
        return rc;

    if (original_address > 0xFFFFFFFFu - input_length)
        return ARM32_INSN_INVALID;
    resume_address = original_address + input_length;
    if (isa == ARM32_INSN_THUMB)
        resume_address |= 1u;

    if (destination_address > 0xFFFFFFFFu - relocated_length)
        return ARM32_INSN_INVALID;
    rc = arm32_make_entry_patch(destination_address + relocated_length,
                                resume_address, isa,
                                staged + relocated_length,
                                (uint32_t)sizeof(staged) - relocated_length,
                                &jump_length);
    if (rc != ARM32_INSN_OK)
        return rc;

    if (relocated_length + jump_length > output_capacity)
        return ARM32_INSN_NO_SPACE;
    {
        uint32_t i;
        for (i = 0; i < relocated_length + jump_length; i++)
            output[i] = staged[i];
    }
    *output_length = relocated_length + jump_length;
    return ARM32_INSN_OK;
}
