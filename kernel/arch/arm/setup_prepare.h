/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef KP_ARM32_SETUP_PREPARE_H
#define KP_ARM32_SETUP_PREPARE_H

#include <stdint.h>
#include "../../base/setup.h"
#include "../../base/start.h"

/*
 * Checked arithmetic shared by the future AArch32 setup_prepare path.
 * Physical addresses and image offsets remain uint64_t on AAPCS32.
 * Return 0 on success and -1 for underflow/overflow or invalid ranges.
 */
int kp_arm32_u64_add(uint64_t a, uint64_t b, uint64_t *result);
int kp_arm32_u64_sub(uint64_t a, uint64_t b, uint64_t *result);
int kp_arm32_phys_addr(uint64_t kernel_pa, uint64_t offset, uint64_t *result);
int kp_arm32_start_image_size(uint64_t kpimg_size, uint64_t kp_start,
                              uint64_t link_base, uint64_t *result);
int kp_arm32_start_copy_size(uint64_t start_image_size, uint64_t extra_size,
                             uint64_t *result);
int kp_arm32_map_backup_size(uint64_t map_start, uint64_t map_end,
                             uint64_t map_max_size, uint64_t *result);


/*
 * Stage start metadata without casting a 64-bit physical address to a
 * 32-bit C pointer. map_backup_source must already be mapped by the caller.
 */
int kp_arm32_prepare_start_metadata(const setup_header_t *header,
                                    const setup_preset_t *setup,
                                    start_preset_t *start,
                                    map_data_t *map,
                                    uint64_t kernel_pa,
                                    uint64_t kpimg_size,
                                    uint64_t kp_start_offset,
                                    uint64_t link_base,
                                    const void *map_backup_source,
                                    uint64_t map_size,
                                    uint64_t map_backup_available);

#endif /* KP_ARM32_SETUP_PREPARE_H */
