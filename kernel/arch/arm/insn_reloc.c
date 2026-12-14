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

int arm32_relocate_branch(uint32_t original_address, uint32_t destination_address,
                          uint32_t stolen_start, uint32_t stolen_end,
                          enum arm32_instruction_set isa,
                          const uint8_t *original, uint8_t *output,
                          uint32_t output_capacity, uint8_t *output_length)
{
    struct arm32_insn_info info;
    uint32_t target, pc;
    int32_t delta;
    int rc;

    if (!original || !output || !output_length ||
        (stolen_end && stolen_end < stolen_start))
        return ARM32_INSN_INVALID;
    *output_length = 0;

    rc = arm32_decode_branch(original_address, isa, original, &info);
    if (rc != ARM32_INSN_OK)
        return rc;
    if (output_capacity < info.length)
        return ARM32_INSN_NO_SPACE;

    target = info.target & ~1u;
    if (stolen_end > stolen_start && target >= stolen_start && target < stolen_end)
        return ARM32_INSN_BRANCH_IN_STOLEN_RANGE;

    if (isa == ARM32_INSN_ARM) {
        if ((destination_address & 3u) || info.length != 4)
            return ARM32_INSN_INVALID;
        pc = destination_address + 8u;
        delta = (int32_t)(target - pc);
        if ((delta & 3) || delta < -33554432 || delta > 33554428)
            return ARM32_INSN_BRANCH_OUT_OF_RANGE;
        {
            uint32_t imm24 = ((uint32_t)(delta >> 2)) & 0x00ffffffu;
            uint32_t link = info.kind == ARM32_BRANCH_BL ? (1u << 24) : 0;
            uint32_t encoded = ((uint32_t)info.condition << 28) |
                               0x0a000000u | link | imm24;
            write_le32(output, encoded);
        }
    } else {
        if ((destination_address & 1u) || info.length != 2)
            return ARM32_INSN_INVALID;
        pc = destination_address + 4u;
        delta = (int32_t)(target - pc);
        if (delta & 1)
            return ARM32_INSN_BRANCH_OUT_OF_RANGE;
        if (info.kind == ARM32_BRANCH_CONDITIONAL) {
            if (delta < -256 || delta > 254)
                return ARM32_INSN_BRANCH_OUT_OF_RANGE;
            write_le16(output, (uint16_t)(0xd000u |
                      ((uint16_t)info.condition << 8) |
                      (((uint32_t)(delta >> 1)) & 0xffu)));
        } else if (info.kind == ARM32_BRANCH_B) {
            if (delta < -2048 || delta > 2046)
                return ARM32_INSN_BRANCH_OUT_OF_RANGE;
            write_le16(output, (uint16_t)(0xe000u |
                      (((uint32_t)(delta >> 1)) & 0x7ffu)));
        } else {
            /* Thumb-1 BL is a two-halfword sequence and is not decoded yet. */
            return ARM32_INSN_PC_RELATIVE_UNSUPPORTED;
        }
    }

    *output_length = info.length;
    return ARM32_INSN_OK;
}
