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

static int relocate_decoded_branch(uint32_t destination_address,
                                   uint32_t branch_target,
                                   const struct arm32_insn_info *info,
                                   uint8_t *output, uint32_t output_capacity)
{
    uint32_t target = branch_target & ~1u;
    uint32_t pc;
    int64_t delta;

    if (!info || !output)
        return ARM32_INSN_INVALID;
    if (output_capacity < info->length)
        return ARM32_INSN_NO_SPACE;

    if (info->instruction_set == ARM32_INSN_ARM) {
        if ((destination_address & 3u) || info->length != 4)
            return ARM32_INSN_INVALID;
        if (destination_address > UINT32_MAX - 8u)
            return ARM32_INSN_INVALID;
        pc = destination_address + 8u;
        delta = (int64_t)(uint64_t)target - (int64_t)(uint64_t)pc;
        if ((delta & 3) || delta < -33554432LL || delta > 33554428LL)
            return ARM32_INSN_BRANCH_OUT_OF_RANGE;
        {
            uint32_t imm24 = ((uint32_t)(delta / 4)) & 0x00ffffffu;
            uint32_t link = info->kind == ARM32_BRANCH_BL ? (1u << 24) : 0;
            uint32_t encoded = ((uint32_t)info->condition << 28) |
                               0x0a000000u | link | imm24;
            write_le32(output, encoded);
        }
    } else if (info->instruction_set == ARM32_INSN_THUMB) {
        if ((destination_address & 1u) || destination_address > UINT32_MAX - 4u)
            return ARM32_INSN_INVALID;
        if (info->length == 2) {
            pc = destination_address + 4u;
            delta = (int64_t)(uint64_t)target - (int64_t)(uint64_t)pc;
            if (delta & 1)
                return ARM32_INSN_BRANCH_OUT_OF_RANGE;
            if (info->kind == ARM32_BRANCH_CONDITIONAL) {
                if (delta < -256LL || delta > 254LL)
                    return ARM32_INSN_BRANCH_OUT_OF_RANGE;
                write_le16(output, (uint16_t)(0xd000u |
                          ((uint16_t)info->condition << 8) |
                          (((uint32_t)(delta / 2)) & 0xffu)));
            } else if (info->kind == ARM32_BRANCH_B) {
                if (delta < -2048LL || delta > 2046LL)
                    return ARM32_INSN_BRANCH_OUT_OF_RANGE;
                write_le16(output, (uint16_t)(0xe000u |
                          (((uint32_t)(delta / 2)) & 0x7ffu)));
            } else {
                return ARM32_INSN_PC_RELATIVE_UNSUPPORTED;
            }
        } else if (info->length == 4) {
            uint32_t imm, s, j1, j2, imm10, imm11;
            pc = destination_address + 4u;
            delta = (int64_t)(uint64_t)target - (int64_t)(uint64_t)pc;
            if (delta & 1)
                return ARM32_INSN_BRANCH_OUT_OF_RANGE;

            if (info->kind == ARM32_BRANCH_B) {
                if (delta < -16777216LL || delta > 16777214LL)
                    return ARM32_INSN_BRANCH_OUT_OF_RANGE;
                imm = (uint32_t)delta & 0x01ffffffu;
                s = (imm >> 24) & 1u;
                {
                    uint32_t i1 = (imm >> 23) & 1u;
                    uint32_t i2 = (imm >> 22) & 1u;
                    j1 = !(i1 ^ s);
                    j2 = !(i2 ^ s);
                }
                imm10 = (imm >> 12) & 0x3ffu;
                imm11 = (imm >> 1) & 0x7ffu;
                write_le16(output, (uint16_t)(0xf000u | (s << 10) | imm10));
                write_le16(output + 2, (uint16_t)(0x9000u |
                          (j1 << 13) | (j2 << 11) | imm11));
            } else if (info->kind == ARM32_BRANCH_CONDITIONAL) {
                if (delta < -1048576LL || delta > 1048574LL)
                    return ARM32_INSN_BRANCH_OUT_OF_RANGE;
                imm = (uint32_t)delta & 0x001fffffu;
                s = (imm >> 20) & 1u;
                j2 = (imm >> 19) & 1u;
                j1 = (imm >> 18) & 1u;
                imm10 = (imm >> 12) & 0x3fu;
                imm11 = (imm >> 1) & 0x7ffu;
                write_le16(output, (uint16_t)(0xf000u | (s << 10) |
                          ((uint32_t)info->condition << 6) | imm10));
                write_le16(output + 2, (uint16_t)(0x8000u |
                          (j1 << 13) | (j2 << 11) | imm11));
            } else {
                return ARM32_INSN_PC_RELATIVE_UNSUPPORTED;
            }
        } else {
            return ARM32_INSN_INVALID;
        }
    } else {
        return ARM32_INSN_INVALID;
    }

    return ARM32_INSN_OK;
}

int arm32_relocate_branch(uint32_t original_address, uint32_t destination_address,
                          uint32_t stolen_start, uint32_t stolen_end,
                          enum arm32_instruction_set isa,
                          const uint8_t *original, uint8_t *output,
                          uint32_t output_capacity, uint8_t *output_length)
{
    struct arm32_insn_info info;
    uint32_t target;
    int rc;

    if (!output_length)
        return ARM32_INSN_INVALID;
    *output_length = 0;
    if (!original || !output ||
        (stolen_end && stolen_end < stolen_start))
        return ARM32_INSN_INVALID;

    rc = arm32_decode_branch(original_address, isa, original, &info);
    if (rc != ARM32_INSN_OK)
        return rc;

    target = info.target & ~1u;
    if (stolen_end > stolen_start && target >= stolen_start && target < stolen_end)
        return ARM32_INSN_BRANCH_IN_STOLEN_RANGE;

    rc = relocate_decoded_branch(destination_address, info.target, &info,
                                 output, output_capacity);
    if (rc == ARM32_INSN_OK)
        *output_length = info.length;
    return rc;
}

int arm32_relocate_block(uint32_t original_address, uint32_t destination_address,
                         enum arm32_instruction_set isa,
                         const uint8_t *input, uint32_t input_length,
                         uint8_t *output, uint32_t output_capacity,
                         uint32_t *output_length)
{
    struct arm32_insn_info decoded[ARM32_RELOC_MAX_INSNS];
    uint16_t offsets[ARM32_RELOC_MAX_INSNS];
    uint8_t lengths[ARM32_RELOC_MAX_INSNS];
    uint8_t staged[ARM32_RELOC_MAX_INSNS * 4u];
    uint32_t count = 0, offset = 0, i;

    if (!output_length)
        return ARM32_INSN_INVALID;
    *output_length = 0;
    if (!input || !output || input_length == 0 ||
        (isa != ARM32_INSN_ARM && isa != ARM32_INSN_THUMB))
        return ARM32_INSN_INVALID;
    if (input_length > output_capacity)
        return ARM32_INSN_NO_SPACE;
    if (original_address > UINT32_MAX - input_length ||
        destination_address > UINT32_MAX - input_length)
        return ARM32_INSN_INVALID;

    while (offset < input_length) {
        struct arm32_insn_info info;
        int rc;
        if (count == ARM32_RELOC_MAX_INSNS)
            return ARM32_INSN_TOO_MANY_INSNS;
        if (offset > 0xffffu)
            return ARM32_INSN_INVALID;
        rc = arm32_decode_branch(original_address + offset, isa,
                                 input + offset, &info);
        if (rc != ARM32_INSN_OK && rc != ARM32_INSN_NOT_BRANCH)
            return rc;
        if (info.length == 0 || info.length > input_length - offset)
            return ARM32_INSN_INVALID;
        offsets[count] = (uint16_t)offset;
        lengths[count] = info.length;
        decoded[count] = info;
        offset += info.length;
        count++;
    }
    if (offset != input_length)
        return ARM32_INSN_INVALID;

    for (i = 0; i < count; i++) {
        uint32_t src_off = offsets[i];
        uint32_t dst_off = src_off;
        struct arm32_insn_info *info = &decoded[i];
        if (info->kind == ARM32_BRANCH_NONE) {
            uint32_t j;
            for (j = 0; j < lengths[i]; j++)
                staged[dst_off + j] = input[src_off + j];
            continue;
        }
        {
            uint32_t target = info->target;
            uint32_t raw_target = target & ~1u;
            uint32_t block_end = original_address + input_length;
            if (raw_target >= original_address && raw_target < block_end) {
                uint32_t target_off = raw_target - original_address;
                uint32_t mapped = UINT32_MAX;
                uint32_t k;
                for (k = 0; k < count; k++) {
                    if (offsets[k] == target_off) {
                        mapped = offsets[k];
                        break;
                    }
                }
                if (mapped == UINT32_MAX)
                    return ARM32_INSN_BRANCH_IN_STOLEN_RANGE;
                target = destination_address + mapped;
                if (isa == ARM32_INSN_THUMB)
                    target |= 1u;
            }
            {
                int rc = relocate_decoded_branch(destination_address + dst_off,
                                                 target, info,
                                                 staged + dst_off,
                                                 (uint32_t)sizeof(staged) - dst_off);
                if (rc != ARM32_INSN_OK)
                    return rc;
            }
        }
    }

    for (i = 0; i < input_length; i++)
        output[i] = staged[i];
    *output_length = input_length;
    return ARM32_INSN_OK;
}
