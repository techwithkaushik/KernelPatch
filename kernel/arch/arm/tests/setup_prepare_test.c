/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "../setup_prepare.h"
#include <stdio.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expr); return 1; \
} } while (0)

int main(void)
{
    uint64_t out = 0;
    /* Preserve >32-bit LPAE physical addresses through offset arithmetic. */
    CHECK(kp_arm32_phys_addr(0x00000012F0000000ULL, 0x12345678ULL, &out) == 0);
    CHECK(out == 0x0000001302345678ULL);
    CHECK(kp_arm32_phys_addr(0xFFFFFFFFFFFFFFF0ULL, 0x20ULL, &out) == -1);
    CHECK(kp_arm32_u64_sub(0x100000000ULL, 0x1000ULL, &out) == 0);
    CHECK(out == 0xFFFFF000ULL);
    CHECK(kp_arm32_u64_sub(1, 2, &out) == -1);
    CHECK(kp_arm32_u64_add(0xFFFFFFFFFFFFFFFFULL, 1, &out) == -1);
    CHECK(kp_arm32_u64_add(1, 2, 0) == -1);
    CHECK(kp_arm32_u64_sub(2, 1, 0) == -1);

    /* start_img_size = kpimg_size - (_kp_start - _link_base). */
    CHECK(kp_arm32_start_image_size(0x900000ULL, 0x810000ULL,
                                    0x800000ULL, &out) == 0);
    CHECK(out == 0x8F0000ULL);
    CHECK(kp_arm32_start_image_size(0x1000, 0x2000, 0x1000, &out) == -1);
    CHECK(kp_arm32_start_image_size(0x1000, 0x0FFF, 0x1000, &out) == -1);

    CHECK(kp_arm32_start_copy_size(0x8F0000ULL, 0x1234ULL, &out) == 0);
    CHECK(out == 0x8F1234ULL);
    CHECK(kp_arm32_start_copy_size(UINT64_MAX, 1, &out) == -1);

    CHECK(kp_arm32_map_backup_size(0x1000, 0x1800, 0x1000, &out) == 0);
    CHECK(out == 0x1000);
    CHECK(kp_arm32_map_backup_size(0x1000, 0x2800, 0x1000, &out) == 0);
    CHECK(out == 0x1800);
    CHECK(kp_arm32_map_backup_size(0x2000, 0x1000, 0x1000, &out) == -1);
    CHECK(kp_arm32_map_backup_size(0x1000, 0x1800, 0x1000, 0) == -1);

    puts("ARM32 setup 64-bit arithmetic: PASS");
    return 0;
}
