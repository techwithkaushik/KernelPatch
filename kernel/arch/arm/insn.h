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

int arm32_decode_branch(uint32_t address, enum arm32_instruction_set isa,
                        const uint8_t *bytes, struct arm32_insn_info *info);
int arm32_relocate_branch(uint32_t original_address, uint32_t destination_address,
                          uint32_t stolen_start, uint32_t stolen_end,
                          enum arm32_instruction_set isa,
                          const uint8_t *original, uint8_t *output,
                          uint32_t output_capacity, uint8_t *output_length);
int arm32_relocate_block(uint32_t original_address, uint32_t destination_address,
                         enum arm32_instruction_set isa,
                         const uint8_t *input, uint32_t input_length,
                         uint8_t *output, uint32_t output_capacity,
                         uint32_t *output_length);
int arm32_make_entry_patch(uint32_t site_address, uint32_t target_address,
                           enum arm32_instruction_set isa,
                           uint8_t *output, uint32_t output_capacity,
                           uint32_t *patch_length);

/* Build relocated stolen instructions followed by an absolute jump to the
 * first untouched instruction. original_address/destination_address are
 * instruction addresses (bit 0 clear); input_length must be a whole-instruction
 * span at least as large as the entry patch. This is a byte builder only:
 * caller still owns executable memory allocation, cache/TLB maintenance,
 * synchronization, and atomic text installation. */
int arm32_build_trampoline(uint32_t original_address, uint32_t destination_address,
                           enum arm32_instruction_set isa,
                           const uint8_t *input, uint32_t input_length,
                           uint8_t *output, uint32_t output_capacity,
                           uint32_t *output_length);

#endif
