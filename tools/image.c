/* SPDX-License-Identifier: GPL-2.0-or-later */
/* 
 * Copyright (C) 2023 bmax121. All Rights Reserved.
 */

#include "image.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <zlib.h>

#include "order.h"
#include "common.h"

#define EFI_MAGIC_SIG "MZ"
#define KERNEL_MAGIC "ARM\x64"

#define ARM32_ZIMAGE_BRANCH_OFFSET 0x20
#define ARM32_ZIMAGE_MAGIC_OFFSET 0x24

int is_arm32_zimage(const char *img, int32_t imglen)
{
    static const unsigned char magic[4] = { 0x18, 0x28, 0x6f, 0x01 };
    if (!img || imglen < ARM32_ZIMAGE_MAGIC_OFFSET + (int32_t)sizeof(magic)) return 0;
    return memcmp(img + ARM32_ZIMAGE_MAGIC_OFFSET, magic, sizeof(magic)) == 0;
}

static uint32_t read_le32_unaligned(const char *p)
{
    const unsigned char *b = (const unsigned char *)p;
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) |
           ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

static kernel_arch_t detect_kernel_arch_header(const unsigned char *img, size_t len)
{
    static const unsigned char arm64_magic[4] = { 0x41, 0x52, 0x4d, 0x64 };
    if (!img) return KERNEL_ARCH_UNKNOWN;
    if (len >= ARM32_ZIMAGE_MAGIC_OFFSET + 4 &&
        memcmp(img + ARM32_ZIMAGE_MAGIC_OFFSET, (const unsigned char[]){0x18, 0x28, 0x6f, 0x01}, 4) == 0)
        return KERNEL_ARCH_ARM32;
    if (len >= 0x3c && memcmp(img + 0x38, arm64_magic, sizeof(arm64_magic)) == 0)
        return KERNEL_ARCH_ARM64;
    return KERNEL_ARCH_UNKNOWN;
}

/* Validate a complete gzip stream while retaining only its first 64 bytes. */
static kernel_arch_t detect_gzip_kernel_arch(const unsigned char *img, size_t len)
{
    z_stream zs;
    unsigned char out[16384];
    unsigned char header[64];
    size_t header_len = 0;
    int zr;
    memset(&zs, 0, sizeof(zs));
    if (inflateInit2(&zs, 15 + 16) != Z_OK) return KERNEL_ARCH_UNKNOWN;
    zs.next_in = (Bytef *)img;
    zs.avail_in = (uInt)len;
    do {
        zs.next_out = out;
        zs.avail_out = sizeof(out);
        zr = inflate(&zs, Z_NO_FLUSH);
        size_t produced = sizeof(out) - zs.avail_out;
        if (header_len < sizeof(header) && produced) {
            size_t take = sizeof(header) - header_len;
            if (take > produced) take = produced;
            memcpy(header + header_len, out, take);
            header_len += take;
        }
        if (zr != Z_OK && zr != Z_STREAM_END) {
            inflateEnd(&zs);
            return KERNEL_ARCH_UNKNOWN;
        }
        if (zr == Z_OK && produced == 0 && zs.avail_in == 0) {
            inflateEnd(&zs);
            return KERNEL_ARCH_UNKNOWN; /* truncated stream */
        }
    } while (zr != Z_STREAM_END);
    /* Reject trailing bytes/multiple members rather than guessing at framing. */
    int clean_end = zs.avail_in == 0;
    inflateEnd(&zs);
    if (!clean_end) return KERNEL_ARCH_UNKNOWN;
    return detect_kernel_arch_header(header, header_len);
}

kernel_arch_t detect_kernel_arch(const char *img, int32_t imglen)
{
    const unsigned char *bytes = (const unsigned char *)img;
    if (!img || imglen <= 0) return KERNEL_ARCH_UNKNOWN;
    kernel_arch_t raw = detect_kernel_arch_header(bytes, (size_t)imglen);
    if (raw != KERNEL_ARCH_UNKNOWN) return raw;
    if (imglen >= 2 && bytes[0] == 0x1f && bytes[1] == 0x8b)
        return detect_gzip_kernel_arch(bytes, (size_t)imglen);
    return KERNEL_ARCH_UNKNOWN;
}


/* Read the 64-byte KernelPatch setup header; flags are little-endian u64 at 0x10. */
kernel_arch_t detect_kpimg_arch(const char *img, int32_t imglen)
{
    const unsigned char *b = (const unsigned char *)img;
    uint64_t flags = 0;
    if (!img || imglen < 0x40 || memcmp(b, "KP1158", 6) != 0)
        return KERNEL_ARCH_UNKNOWN;
    for (unsigned int i = 0; i < 8; ++i)
        flags |= (uint64_t)b[0x10 + i] << (i * 8);
    if ((flags & (1ULL << 2)) && (flags & (1ULL << 3)))
        return KERNEL_ARCH_UNKNOWN;
    if (flags & (1ULL << 2)) return KERNEL_ARCH_UNKNOWN; /* x86_64 */
    if (flags & (1ULL << 3)) return KERNEL_ARCH_ARM32;
    return KERNEL_ARCH_ARM64;
}

int get_arm32_zimage_info(arm32_zimage_info_t *info, const char *img, int32_t imglen)
{
    const int32_t header_end = 0x3c;

    /*
     * The parser is also used by offline inspection tools. Never leave stale
     * metadata in the caller's structure when validation fails.
     */
    if (!info) return -1;
    memset(info, 0, sizeof(*info));
    if (!img || !is_arm32_zimage(img, imglen) || imglen < header_end) return -1;

    /* The ARM zImage header stores linker symbols at 0x28 and 0x2c. */
    /*
     * Linux enters the zImage in A32 state. CONFIG_THUMB2_KERNEL switches
     * state with "sub pc, pc, #3" at 0x1c before executing W(b) at 0x20.
     * Recognize that exact state-switch instruction; do not infer Thumb
     * merely from a branch-shaped byte sequence.
     */
    uint32_t state_switch = read_le32_unaligned(img + 0x1c);
    uint32_t branch = read_le32_unaligned(img + ARM32_ZIMAGE_BRANCH_OFFSET);
    uint32_t start = read_le32_unaligned(img + 0x28);
    uint32_t end = read_le32_unaligned(img + 0x2c);
    int64_t target;
    int is_thumb = state_switch == 0xe24ff003u;

    if (is_thumb) {
        const unsigned char *b = (const unsigned char *)img + ARM32_ZIMAGE_BRANCH_OFFSET;
        uint16_t first = (uint16_t)b[0] | ((uint16_t)b[1] << 8);
        uint16_t second = (uint16_t)b[2] | ((uint16_t)b[3] << 8);
        unsigned int s = (first >> 10) & 1u;
        unsigned int j1 = (second >> 13) & 1u;
        unsigned int j2 = (second >> 11) & 1u;
        unsigned int i1 = !(j1 ^ s);
        unsigned int i2 = !(j2 ^ s);
        uint32_t imm25 = (s << 24) | (i1 << 23) | (i2 << 22) |
                         ((uint32_t)(first & 0x03ffu) << 12) |
                         ((uint32_t)(second & 0x07ffu) << 1);
        int32_t displacement = (imm25 & 0x01000000u)
                                   ? (int32_t)(imm25 | 0xfe000000u)
                                   : (int32_t)imm25;

        /* W(b) must be an unconditional Thumb-2 B.W, never BL/BLX/B<cond>.W. */
        if ((first & 0xf800u) != 0xf000u ||
            (second & 0xd000u) != 0x9000u)
            return -1;
        target = (int64_t)ARM32_ZIMAGE_BRANCH_OFFSET + 4 + displacement;
        if (target < header_end || target >= imglen || (target & 1) != 0)
            return -1;
    } else {
        uint32_t opcode = (branch >> 25) & 7u;
        uint32_t condition = branch >> 28;
        uint32_t imm24 = branch & 0x00ffffffu;
        int32_t signed_imm24 = (imm24 & 0x00800000u)
                                   ? (int32_t)(imm24 | 0xff000000u)
                                   : (int32_t)imm24;
        target = ARM32_ZIMAGE_BRANCH_OFFSET + 8 + ((int64_t)signed_imm24 * 4);

        /* A32 unconditional B only: reject BL, BLX and conditional branches. */
        if (opcode != 5u || condition != 0xeu ||
            (branch & 0x01000000u) != 0 ||
            target < header_end || target >= imglen || (target & 3) != 0)
            return -1;
    }

    if (end <= start || (start & 3u))
        return -1;

    info->start_address = start;
    info->end_address = end;
    info->linked_size = end - start;
    info->entry_branch = branch;
    info->entry_offset = (uint32_t)target;
    info->entry_instruction_set = is_thumb ? 1u : 0u;
    return 0;
}

typedef struct
{
    union _entry
    {
        // #ifdef CONFIG_EFI
        struct _efi
        {
            uint8_t mz[4]; // "MZ" signature required by UEFI.
            uint32_t b_insn; // branch to kernel start, magic
        } efi;
        // #else
        struct _nefi
        {
            uint32_t b_insn; // branch to kernel start, magic
            uint32_t reserved0;
        } nefi;
        // #endif
    } hdr;

    uint64_t kernel_offset; // Image load load_offset from start of RAM, little-endian
    uint64_t kernel_size_le; // Effective size of kernel image, little-endian
    uint64_t kernel_flag_le; // Informative flags, little-endian

    uint64_t reserved0;
    uint64_t reserved1;
    uint64_t reserved2;

    char magic[4]; // Magic number "ARM\x64"

    union _pe
    {
        // #ifdef CONFIG_EFI
        uint64_t pe_offset; // Offset to the PE header.
        // #else
        uint64_t npe_reserved;
        // #endif
    } pe;
} arm64_hdr_t;

int32_t get_kernel_info(kernel_info_t *kinfo, const char *img, int32_t imglen)
{
    if (!kinfo || !img) tools_loge_exit("empty kernel image or output info\n");
    if (is_arm32_zimage(img, imglen)) {
        tools_loge_exit("ARM32 zImage detected; ARM32 image parsing and patching are not integrated yet\n");
    }
    if (imglen < (int32_t)sizeof(arm64_hdr_t)) {
        tools_loge_exit("kernel image too small for ARM64 Image header: %d bytes\n", imglen);
    }

    kinfo->is_be = 0;

    arm64_hdr_t *khdr = (arm64_hdr_t *)img;
    if (memcmp(khdr->magic, KERNEL_MAGIC, sizeof(khdr->magic))) {
        tools_loge_exit("kernel image magic error: %02x %02x %02x %02x\n",
                        (unsigned char)khdr->magic[0], (unsigned char)khdr->magic[1],
                        (unsigned char)khdr->magic[2], (unsigned char)khdr->magic[3]);
    }

    kinfo->uefi = !strncmp((const char *)khdr->hdr.efi.mz, EFI_MAGIC_SIG, strlen(EFI_MAGIC_SIG));

    uint32_t b_primary_entry_insn;
    uint32_t b_stext_insn_offset;
    if (kinfo->uefi) {
        b_primary_entry_insn = khdr->hdr.efi.b_insn;
        b_stext_insn_offset = 4;
    } else {
        b_primary_entry_insn = khdr->hdr.nefi.b_insn;
        b_stext_insn_offset = 0;
    }
    kinfo->b_stext_insn_offset = b_stext_insn_offset;

    b_primary_entry_insn = u32le(b_primary_entry_insn);
    if ((b_primary_entry_insn & 0xFC000000) != 0x14000000) {
        tools_loge_exit("kernel primary entry: %x\n", b_primary_entry_insn);
    } else {
        uint32_t imm = (b_primary_entry_insn & 0x03ffffff) << 2;
        kinfo->primary_entry_offset = imm + b_stext_insn_offset;
    }

    kinfo->load_offset = u64le(khdr->kernel_offset);
    kinfo->kernel_size = u64le(khdr->kernel_size_le);

    uint8_t flag = u64le(khdr->kernel_flag_le) & 0x0f;
    kinfo->is_be = flag & 0x01;

    if (kinfo->is_be) tools_loge_exit("kernel unexpected arm64 big endian img\n");

    switch ((flag & 0b0110) >> 1) {
    case 2: // 16k
        kinfo->page_shift = 14;
        break;
    case 3: // 64k
        kinfo->page_shift = 16;
        break;
    case 1: // 4k
    default:
        kinfo->page_shift = 12;
    }

    tools_logi("kernel image_size: 0x%08x\n", imglen);
    tools_logi("kernel uefi header: %s\n", kinfo->uefi ? "true" : "false");
    tools_logi("kernel load_offset: 0x%08x\n", kinfo->load_offset);
    tools_logi("kernel kernel_size: 0x%08x\n", kinfo->kernel_size);
    tools_logi("kernel page_shift: %d\n", kinfo->page_shift);

    return 0;
}

int32_t kernel_resize(kernel_info_t *kinfo, char *img, int32_t size)
{
    if (!kinfo || !img) tools_loge_exit("empty kernel image or output info\n");
    if (is_arm32_zimage(img, size)) {
        tools_loge_exit("refusing to resize ARM32 zImage as an ARM64 Image\n");
    }
    if (size < (int32_t)sizeof(arm64_hdr_t)) {
        tools_loge_exit("kernel image too small to resize ARM64 Image header: %d bytes\n", size);
    }
    arm64_hdr_t *khdr = (arm64_hdr_t *)img;
    uint64_t ksize = size;
    if (is_be() ^ kinfo->is_be) ksize = u64swp(size);
    khdr->kernel_size_le = ksize;
    return 0;
}