/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "setup_prepare.h"

#define KP_ARM32_U64_MAX ((uint64_t)~(uint64_t)0)

int kp_arm32_u64_add(uint64_t a, uint64_t b, uint64_t *result)
{
    if (!result || b > KP_ARM32_U64_MAX - a)
        return -1;
    *result = a + b;
    return 0;
}

int kp_arm32_u64_sub(uint64_t a, uint64_t b, uint64_t *result)
{
    if (!result || a < b)
        return -1;
    *result = a - b;
    return 0;
}

int kp_arm32_phys_addr(uint64_t kernel_pa, uint64_t offset, uint64_t *result)
{
    return kp_arm32_u64_add(kernel_pa, offset, result);
}

int kp_arm32_start_image_size(uint64_t kpimg_size, uint64_t kp_start,
                              uint64_t link_base, uint64_t *result)
{
    uint64_t image_offset;
    if (kp_arm32_u64_sub(kp_start, link_base, &image_offset))
        return -1;
    /* A zero-byte start image cannot provide an entry stub to relocate. */
    if (image_offset >= kpimg_size)
        return -1;
    return kp_arm32_u64_sub(kpimg_size, image_offset, result);
}

int kp_arm32_start_copy_size(uint64_t start_image_size, uint64_t extra_size,
                             uint64_t *result)
{
    return kp_arm32_u64_add(start_image_size, extra_size, result);
}

int kp_arm32_map_backup_size(uint64_t map_start, uint64_t map_end,
                             uint64_t map_max_size, uint64_t *result)
{
    uint64_t map_size;
    if (!result || kp_arm32_u64_sub(map_end, map_start, &map_size))
        return -1;
    *result = map_size > map_max_size ? map_size : map_max_size;
    return 0;
}
