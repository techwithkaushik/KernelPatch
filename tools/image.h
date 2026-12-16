/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Copyright (C) 2023 KernelPatch Contributors.
 */
#ifndef _KP_TOOL_IMAGE_H_
#define _KP_TOOL_IMAGE_H_

#include <stdint.h>

typedef struct
{
    int8_t is_be;
    int8_t uefi;
    int32_t load_offset;
    int32_t kernel_size;
    int32_t page_shift;
    int32_t b_stext_insn_offset;
    int32_t primary_entry_offset;
} kernel_info_t;

/*
 * Read-only fields from the legacy 32-bit ARM zImage header.
 * start_address/end_address are the linker symbols stored at offsets
 * 0x28/0x2c; they are not host pointers or file offsets.
 */
typedef struct
{
    uint32_t start_address;
    uint32_t end_address;
    uint32_t linked_size;
    uint32_t entry_branch;
    uint32_t entry_offset; /* file-relative target of the branch at 0x20 */
    uint8_t entry_instruction_set; /* 0 = A32, 1 = Thumb-2 */
} arm32_zimage_info_t;

typedef enum { KERNEL_ARCH_UNKNOWN = 0, KERNEL_ARCH_ARM32 = 1, KERNEL_ARCH_ARM64 = 2 } kernel_arch_t;
kernel_arch_t detect_kernel_arch(const char *img, int32_t imglen);
kernel_arch_t detect_kpimg_arch(const char *img, int32_t imglen);
int is_arm32_zimage(const char *img, int32_t imglen);
int get_arm32_zimage_info(arm32_zimage_info_t *info, const char *img, int32_t imglen);

int32_t get_kernel_info(kernel_info_t *kinfo, const char *img, int32_t imglen);
int32_t kernel_resize(kernel_info_t *kinfo, char *img, int32_t size);

#endif
