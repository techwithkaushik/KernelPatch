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
int kp_arm32_start_runtime_size(uint64_t kp_start, uint64_t kp_end,
                                uint64_t *result);
int kp_arm32_start_copy_size(uint64_t start_image_size, uint64_t extra_size,
                             uint64_t *result);
int kp_arm32_map_backup_size(uint64_t map_start, uint64_t map_end,
                             uint64_t map_max_size, uint64_t *result);

/*
 * A physical-address-safe description of the start-image relocation.
 * No field is a C pointer: callers must establish an appropriate virtual
 * mapping before copying to destination_pa.
 */
/*
 * Validated memory-move/reservation sizes for the ARM32 paging_init hook.
 * All addresses and sizes stay 64-bit; this is a plan only, not a mapper.
 */
typedef struct {
    uint64_t old_start_pa;
    uint64_t reserve_size;
    uint64_t aligned_extra_size;
    uint64_t allocation_size;
    uint64_t page_size;
} kp_arm32_map_memory_plan_t;

int kp_arm32_build_map_memory_plan(const map_data_t *map,
                                   kp_arm32_map_memory_plan_t *plan);

/* Physical-address-safe description of the start-image relocation. */
typedef struct {
    uint64_t source_offset;
    uint64_t destination_pa;
    uint64_t copy_size;
} kp_arm32_start_copy_plan_t;

/*
 * Execute a previously validated relocation plan against caller-provided
 * mappings. image_base covers image_size bytes; destination is a writable
 * mapping of the planned destination PA. The routine validates every range
 * before writing and has memmove semantics for overlapping mappings.
 */
int kp_arm32_execute_start_copy(const kp_arm32_start_copy_plan_t *plan,
                                const void *image_base, uint64_t image_size,
                                void *destination, uint64_t destination_size);

int kp_arm32_build_start_copy_plan(const setup_preset_t *setup,
                                   uint64_t kernel_pa,
                                   uint64_t kpimg_size,
                                   uint64_t kp_start_offset,
                                   uint64_t link_base,
                                   kp_arm32_start_copy_plan_t *plan);


/*
 * Stage start metadata without casting a 64-bit physical address to a
 * 32-bit C pointer. paging_init_instruction_source and map_backup_source
 * must already be mapped by the caller. The former points to the original
 * ARM instruction at setup->paging_init_offset and is staged for hook restore.
 */
int kp_arm32_prepare_start_metadata(const setup_header_t *header,
                                    const setup_preset_t *setup,
                                    start_preset_t *start,
                                    map_data_t *map,
                                    uint64_t kernel_pa,
                                    uint64_t kpimg_size,
                                    uint64_t kp_start_offset,
                                    uint64_t kp_end_offset,
                                    uint64_t link_base,
                                    const void *paging_init_instruction_source,
                                    const void *map_backup_source,
                                    uint64_t map_size,
                                    uint64_t map_backup_available);

#endif /* KP_ARM32_SETUP_PREPARE_H */
