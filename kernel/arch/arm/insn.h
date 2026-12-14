/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef KP_ARM_INSN_H
#define KP_ARM_INSN_H

#include <stdint.h>

#define ARM32_RELOC_MAX_INSNS 64u

enum arm32_insn_status {
    ARM32_INSN_OK = 0,
    ARM32_INSN_NOT_BRANCH = 1,
    ARM32_INSN_PC_RELATIVE_UNSUPPORTED = -1,
    ARM32_INSN_INVALID = -2,
    ARM32_INSN_BRANCH_OUT_OF_RANGE = -3,
    ARM32_INSN_BRANCH_IN_STOLEN_RANGE = -4,
    ARM32_INSN_NO_SPACE = -5,
    ARM32_INSN_TOO_MANY_INSNS = -6,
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
 * until the relocator has an instruction-expansion strategy. */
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

/* Relocate a complete, bounded instruction block. Supported instructions keep
 * their original size; internal branches are remapped only when their target
 * is an instruction boundary. No jump-back, veneers, or literal pools are
 * emitted. input_length must end exactly on an instruction boundary. */
int arm32_relocate_block(uint32_t original_address, uint32_t destination_address,
                         enum arm32_instruction_set isa,
                         const uint8_t *input, uint32_t input_length,
                         uint8_t *output, uint32_t output_capacity,
                         uint32_t *output_length);

/* Encode an absolute A32 or Thumb entry redirect. target_address is a function
 * pointer (bit 0 selects the destination ISA). This only emits patch bytes; it
 * does not determine a safe whole-instruction overwrite length or build a
 * relocated trampoline. */
int arm32_make_entry_patch(uint32_t site_address, uint32_t target_address,
                           enum arm32_instruction_set isa,
                           uint8_t *output, uint32_t output_capacity,
                           uint32_t *patch_length);

#endif
