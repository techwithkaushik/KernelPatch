/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "image.h"

bool log_enable = false;

int main(void)
{
    char image[64] = { 0 };
    static const unsigned char zimage_magic[4] = { 0x18, 0x28, 0x6f, 0x01 };

    assert(!is_arm32_zimage(NULL, sizeof(image)));
    assert(!is_arm32_zimage(image, 0x27));
    assert(!is_arm32_zimage(image, sizeof(image)));

    memcpy(image + 0x24, zimage_magic, sizeof(zimage_magic));
    assert(is_arm32_zimage(image, sizeof(image)));
    assert(is_arm32_zimage(image, 0x28));

    image[0x27] ^= 0x01;
    assert(!is_arm32_zimage(image, sizeof(image)));
    return 0;
}
