/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef KP_ARM_INSN_H
#define KP_ARM_INSN_H

#include <stdint.h>

enum arm32_insn_status {
    ARM32_INSN_OK = 0,
    ARM32_INSN_NOT_BRANCH = 1,
    ARM32_INSN_PC_RELATIVE_UNSUPPORTED = -1,
    ARM32_INSN_INVALID = -2,
    ARM32_INSN_BRANCH_OUT_OF_RANGE = -3,
    ARM32_INSN_BRANCH_IN_STOLEN_RANGE = -4,
    ARM32_INSN_NO_SPACE = -5,
};

enum arm32_instruction_set {
    ARM32_INSN_ARM = 0,
    ARM32_INSN_THUMB = 1,
};

enum arm32_branch_kind {
    ARM32_BRANCH_NONE = 0,
    ARM32_BRANCH_B,
    ARM32_BRANCH_BL,
    ARM32_BRANCH_CONDITIONAL,
};

struct arm32_insn_info {
    uint8_t length;
    uint8_t kind;
    uint8_t instruction_set;
    uint8_t condition;
    uint32_t target;
};

/* Decode only branch forms whose targets can be computed without execution.
 * PC-relative loads/ADR and Thumb-2 wide branches are deliberately rejected
 * until the relocator has an instruction-expansion strategy for them. */
int arm32_decode_branch(uint32_t address, enum arm32_instruction_set isa,
                        const uint8_t *bytes, struct arm32_insn_info *info);

/* Relocate one supported branch. Thumb targets retain bit 0. Branches into
 * [stolen_start, stolen_end) are rejected until a stolen-instruction map exists.
 * This routine emits no veneers/literal pools and never expands instructions. */
int arm32_relocate_branch(uint32_t original_address, uint32_t destination_address,
                          uint32_t stolen_start, uint32_t stolen_end,
                          enum arm32_instruction_set isa,
                          const uint8_t *original, uint8_t *output,
                          uint32_t output_capacity, uint8_t *output_length);

#endif
