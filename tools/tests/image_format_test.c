/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "image.h"

bool log_enable = false;

static void put_le32(char *p, uint32_t value)
{
    p[0] = (char)value;
    p[1] = (char)(value >> 8);
    p[2] = (char)(value >> 16);
    p[3] = (char)(value >> 24);
}

int main(void)
{
    char image[64] = { 0 };
    char arm64_image[64] = { 0 };
    arm32_zimage_info_t info = { 0 };
    static const unsigned char zimage_magic[4] = { 0x18, 0x28, 0x6f, 0x01 };

    assert(detect_kernel_arch(NULL, sizeof(image)) == KERNEL_ARCH_UNKNOWN);
    assert(detect_kernel_arch(image, sizeof(image)) == KERNEL_ARCH_UNKNOWN);
    arm64_image[0x38] = 0x41; arm64_image[0x39] = 0x52;
    arm64_image[0x3a] = 0x4d; arm64_image[0x3b] = 0x64;
    assert(detect_kernel_arch(arm64_image, sizeof(arm64_image)) == KERNEL_ARCH_ARM64);
    assert(detect_kernel_arch(arm64_image, 0x3b) == KERNEL_ARCH_UNKNOWN);
    assert(!is_arm32_zimage(NULL, sizeof(image)));
    assert(!is_arm32_zimage(image, 0x27));
    assert(!is_arm32_zimage(image, sizeof(image)));
    assert(get_arm32_zimage_info(&info, image, sizeof(image)) == -1);
    assert(get_arm32_zimage_info(NULL, image, sizeof(image)) == -1);

    /* The first entry words are not the decompressor branch. */
    put_le32(image, 0xe1a00000u); /* mov r0, r0 */
    /* A32 B +20 from PC=image+0x28 reaches code at 0x3c. */
    put_le32(image + 0x20, 0xea000005u);
    memcpy(image + 0x24, zimage_magic, sizeof(zimage_magic));
    assert(is_arm32_zimage(image, sizeof(image)));
    assert(detect_kernel_arch(image, sizeof(image)) == KERNEL_ARCH_ARM32);
    assert(is_arm32_zimage(image, 0x28));
    assert(get_arm32_zimage_info(&info, image, 0x2f) == -1);

    put_le32(image + 0x28, 0x80008000u);
    put_le32(image + 0x2c, 0x80100000u);
    assert(get_arm32_zimage_info(&info, image, sizeof(image)) == 0);
    assert(info.start_address == 0x80008000u);
    assert(info.end_address == 0x80100000u);
    assert(info.linked_size == 0x000f8000u);
    assert(info.entry_branch == 0xea000005u);
    assert(info.entry_offset == 0x3cu);
    assert(info.entry_instruction_set == 0u);

    /*
     * CONFIG_THUMB2_KERNEL switches to Thumb-2 at 0x1c, then B.W at 0x20
     * branches from PC=0x24 to the first instruction at 0x3c.
     */
    put_le32(image + 0x1c, 0xe24ff003u);
    image[0x20] = 0x00; image[0x21] = 0xf0;
    image[0x22] = 0x0c; image[0x23] = 0xb8;
    assert(get_arm32_zimage_info(&info, image, sizeof(image)) == 0);
    assert(info.entry_offset == 0x3cu);
    assert(info.entry_instruction_set == 1u);

    /* Reject Thumb BL.W and conditional B.W at the zImage entry. */
    image[0x22] = 0x00; image[0x23] = 0xf8;
    assert(get_arm32_zimage_info(&info, image, sizeof(image)) == -1);
    image[0x22] = 0x0c; image[0x23] = 0x80;
    assert(get_arm32_zimage_info(&info, image, sizeof(image)) == -1);

    /* Reject a Thumb branch into the metadata header and one past the file. */
    image[0x22] = 0x0a; image[0x23] = 0xb8; /* target 0x38 */
    assert(get_arm32_zimage_info(&info, image, sizeof(image)) == -1);
    image[0x22] = 0x0e; image[0x23] = 0xb8; /* target 0x40 */
    assert(get_arm32_zimage_info(&info, image, sizeof(image)) == -1);

    /* A Thumb state switch followed by an A32 branch is not a valid header. */
    put_le32(image + 0x20, 0xea000005u);
    assert(get_arm32_zimage_info(&info, image, sizeof(image)) == -1);

    /* Restore the valid A32 fixture for the remaining negative tests. */
    put_le32(image + 0x1c, 0xe1a00000u);
    put_le32(image + 0x20, 0xea000005u);
    assert(get_arm32_zimage_info(&info, image, sizeof(image)) == 0);

    put_le32(image + 0x2c, 0x80008000u);
    info = (arm32_zimage_info_t) {
        .start_address = 1, .end_address = 2, .linked_size = 3,
        .entry_branch = 4, .entry_offset = 5,
    };
    assert(get_arm32_zimage_info(&info, image, sizeof(image)) == -1);
    assert(info.start_address == 0 && info.end_address == 0);
    assert(info.linked_size == 0 && info.entry_branch == 0 && info.entry_offset == 0);
    put_le32(image + 0x2c, 0x80100000u);
    put_le32(image + 0x20, 0xeafffffcu); /* Branch target before header. */
    assert(get_arm32_zimage_info(&info, image, sizeof(image)) == -1);
    put_le32(image + 0x20, 0xfa000002u); /* BLX/unconditional extension, not A32 B. */
    assert(get_arm32_zimage_info(&info, image, sizeof(image)) == -1);
    put_le32(image + 0x20, 0xeb000002u); /* BL: link bit must be clear. */
    assert(get_arm32_zimage_info(&info, image, sizeof(image)) == -1);
    put_le32(image + 0x20, 0x0a000002u); /* Conditional B depends on undefined flags. */
    assert(get_arm32_zimage_info(&info, image, sizeof(image)) == -1);
    put_le32(image + 0x20, 0xea000006u); /* Target is exactly one byte past the buffer. */
    assert(get_arm32_zimage_info(&info, image, sizeof(image)) == -1);
    put_le32(image + 0x20, 0xea000005u);
    put_le32(image + 0x28, 0);
    put_le32(image + 0x2c, 0x80100000u);
    assert(get_arm32_zimage_info(&info, image, sizeof(image)) == 0);
    assert(info.start_address == 0 && info.end_address == 0x80100000u);
    put_le32(image + 0x28, 0x80008002u);
    assert(get_arm32_zimage_info(&info, image, sizeof(image)) == -1);
    put_le32(image + 0x28, 0x80008000u);
    assert(get_arm32_zimage_info(&info, image, sizeof(image)) == 0);

    image[0x27] ^= 0x01;
    assert(!is_arm32_zimage(image, sizeof(image)));
    assert(get_arm32_zimage_info(&info, image, sizeof(image)) == -1);
    return 0;
}
