/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "insn.h"

static int32_t sign_extend(uint32_t value, unsigned int bits)
{
    uint32_t sign = 1u << (bits - 1u);
    if (value & sign)
        return -(int32_t)((1u << bits) - value);
    return (int32_t)value;
}

static uint16_t read_le16(const uint8_t *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t read_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

int arm32_decode_branch(uint32_t address, enum arm32_instruction_set isa,
                        const uint8_t *bytes, struct arm32_insn_info *info)
{
    uint32_t insn;

    if (!info)
        return ARM32_INSN_INVALID;
    info->length = 0;
    info->kind = ARM32_BRANCH_NONE;
    info->instruction_set = (uint8_t)isa;
    info->condition = 0xe;
    info->target = 0;

    if (!bytes || (isa != ARM32_INSN_ARM && isa != ARM32_INSN_THUMB))
        return ARM32_INSN_INVALID;

    if (isa == ARM32_INSN_ARM) {
        if (address & 3u)
            return ARM32_INSN_INVALID;
        insn = read_le32(bytes);
        info->length = 4;

        /* A32 B/BL: cond 101 L imm24; architectural PC is address + 8. */
        if ((insn & 0x0e000000u) == 0x0a000000u) {
            if ((insn >> 28) == 0xfu)
                return ARM32_INSN_PC_RELATIVE_UNSUPPORTED;
            {
                uint32_t imm = insn & 0x00ffffffu;
                int32_t displacement = sign_extend(imm, 24) * 4;
                info->kind = (insn & (1u << 24)) ? ARM32_BRANCH_BL : ARM32_BRANCH_B;
                info->condition = (uint8_t)(insn >> 28);
                info->target = address + 8u + (uint32_t)displacement;
            }
            return ARM32_INSN_OK;
        }

        if (((insn & 0x0c000000u) == 0u && (insn & (1u << 25)) &&
             ((insn >> 16) & 0xfu) == 15u) ||
            ((insn & 0x0c000000u) == 0x04000000u &&
             ((insn >> 16) & 0xfu) == 15u))
            return ARM32_INSN_PC_RELATIVE_UNSUPPORTED;
        return ARM32_INSN_NOT_BRANCH;
    }

    if (address & 1u)
        return ARM32_INSN_INVALID;

    {
        uint16_t first = read_le16(bytes);
        info->length = 2;

        /* Thumb-1 conditional B: 1101 cond imm8 (cond 0..13). */
        if ((first & 0xf000u) == 0xd000u) {
            unsigned int cond = (first >> 8) & 0xfu;
            if (cond >= 0xeu)
                return ARM32_INSN_NOT_BRANCH;
            info->kind = ARM32_BRANCH_CONDITIONAL;
            info->condition = (uint8_t)cond;
            info->target = (address + 4u +
                            (uint32_t)sign_extend(first & 0xffu, 8) * 2u) | 1u;
            return ARM32_INSN_OK;
        }

        /* Thumb-1 unconditional B: 11100 imm11. */
        if ((first & 0xf800u) == 0xe000u) {
            info->kind = ARM32_BRANCH_B;
            info->target = (address + 4u +
                            (uint32_t)sign_extend(first & 0x7ffu, 11) * 2u) | 1u;
            return ARM32_INSN_OK;
        }

        /* Thumb-2 B.W and B<cond>.W. BL/BLX and other wide PC-relative
         * encodings remain unsupported. */
        if ((first & 0xf800u) == 0xf000u) {
            uint16_t second = read_le16(bytes + 2);
            unsigned int s = (first >> 10) & 1u;
            unsigned int j1 = (second >> 13) & 1u;
            unsigned int j2 = (second >> 11) & 1u;
            info->length = 4;

            if ((second & 0xd000u) == 0x9000u) {
                unsigned int i1 = !(j1 ^ s);
                unsigned int i2 = !(j2 ^ s);
                uint32_t imm = (s << 24) | (i1 << 23) | (i2 << 22) |
                               ((uint32_t)(first & 0x03ffu) << 12) |
                               ((uint32_t)(second & 0x07ffu) << 1);
                info->kind = ARM32_BRANCH_B;
                info->target = (address + 4u +
                                (uint32_t)sign_extend(imm, 25)) | 1u;
                return ARM32_INSN_OK;
            }

            if ((second & 0xd000u) == 0x8000u) {
                unsigned int cond = (first >> 6) & 0xfu;
                if (cond >= 0xeu)
                    return ARM32_INSN_PC_RELATIVE_UNSUPPORTED;
                {
                    uint32_t imm = (s << 20) | (j2 << 19) | (j1 << 18) |
                                   ((uint32_t)(first & 0x003fu) << 12) |
                                   ((uint32_t)(second & 0x07ffu) << 1);
                    info->kind = ARM32_BRANCH_CONDITIONAL;
                    info->condition = (uint8_t)cond;
                    info->target = (address + 4u +
                                    (uint32_t)sign_extend(imm, 21)) | 1u;
                }
                return ARM32_INSN_OK;
            }

            return ARM32_INSN_PC_RELATIVE_UNSUPPORTED;
        }

        /* Other Thumb-2 wide encodings are conservatively rejected because
         * this decoder does not yet prove their PC-relative semantics. */
        if ((first & 0xe000u) == 0xe000u) {
            info->length = 4;
            return ARM32_INSN_PC_RELATIVE_UNSUPPORTED;
        }

        if ((first & 0xf800u) == 0x4800u ||
            (first & 0xf800u) == 0xa000u)
            return ARM32_INSN_PC_RELATIVE_UNSUPPORTED;
    }

    return ARM32_INSN_NOT_BRANCH;
}
