/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Compile-time verification of the packed/shared KernelPatch preset ABI
 * under AAPCS32. The assembly bootstrap consumes these exact offsets.
 */
#include <stddef.h>
#include <stdint.h>
#include "../../base/setup.h"
#include "../../base/start.h"
#include "../../include/preset.h"

#define KP_ABI_ASSERT(expr, message) _Static_assert((expr), message)

KP_ABI_ASSERT(sizeof(version_t) == 4, "version_t must remain four bytes");
KP_ABI_ASSERT(sizeof(setup_header_t) == KP_HEADER_SIZE,
              "setup header ABI size changed");

/* setup_preset_t offsets consumed by setup1.S. */
KP_ABI_ASSERT(offsetof(setup_preset_t, kernel_version) == 0,
              "setup kernel_version offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, kimg_size) == 8,
              "setup kimg_size offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, kpimg_size) == 16,
              "setup kpimg_size offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, kernel_size) == 24,
              "setup kernel_size offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, page_shift) == 32,
              "setup page_shift offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, setup_offset) == 40,
              "setup setup_offset offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, start_offset) == 48,
              "setup start_offset offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, extra_size) == 56,
              "setup extra_size offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, map_offset) == 64,
              "setup map_offset offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, map_max_size) == 72,
              "setup map_max_size offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, kallsyms_lookup_name_offset) == 80,
              "setup kallsyms offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, paging_init_offset) == 88,
              "setup paging_init offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, printk_offset) == 96,
              "setup printk offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, map_symbol) == 104,
              "setup map_symbol offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, header_backup) == 160,
              "setup header backup offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, superkey) == 168,
              "setup superkey offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, root_superkey) == 232,
              "setup root superkey offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, sprintf_offset) == 264,
              "setup sprintf offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, symbol_lookup_anchor_offset) == 272,
              "setup symbol anchor offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, kconfig_offset) == 280,
              "setup kconfig offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, kconfig_size) == 288,
              "setup kconfig size offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, btf_offset) == 296,
              "setup BTF offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, btf_size) == 304,
              "setup BTF size offset");
KP_ABI_ASSERT(offsetof(setup_preset_t, patch_config) == 328,
              "setup patch_config offset");
KP_ABI_ASSERT(sizeof(setup_preset_t) == 1352,
              "setup preset size changed");

/* start_preset_t offsets consumed by the relocated ARM32 start stage. */
KP_ABI_ASSERT(offsetof(start_preset_t, header) == 0,
              "start header offset");
KP_ABI_ASSERT(offsetof(start_preset_t, kernel_version) == KP_HEADER_SIZE,
              "start kernel_version offset");
KP_ABI_ASSERT(offsetof(start_preset_t, kallsyms_lookup_name_offset) == 72,
              "start kallsyms offset");
KP_ABI_ASSERT(offsetof(start_preset_t, kernel_size) == 80,
              "start kernel_size offset");
KP_ABI_ASSERT(offsetof(start_preset_t, start_offset) == 88,
              "start start_offset offset");
KP_ABI_ASSERT(offsetof(start_preset_t, extra_size) == 96,
              "start extra_size offset");
KP_ABI_ASSERT(offsetof(start_preset_t, kernel_pa) == 104,
              "start kernel_pa offset");
KP_ABI_ASSERT(offsetof(start_preset_t, map_offset) == 112,
              "start map_offset offset");
KP_ABI_ASSERT(offsetof(start_preset_t, map_backup_len) == 168,
              "start map_backup_len offset");
KP_ABI_ASSERT(offsetof(start_preset_t, map_backup) == 176,
              "start map_backup offset");
KP_ABI_ASSERT(offsetof(start_preset_t, superkey) == 4272,
              "start superkey offset");
KP_ABI_ASSERT(offsetof(start_preset_t, root_superkey) == 4336,
              "start root superkey offset");
KP_ABI_ASSERT(offsetof(start_preset_t, patch_config) == 4368,
              "start patch_config offset");
KP_ABI_ASSERT(sizeof(start_preset_t) == 4880,
              "start preset size changed");

/* map_data_t offsets consumed by map-stage code. */
KP_ABI_ASSERT(offsetof(map_data_t, paging_init_backup) == 0,
              "map paging_init_backup offset");
KP_ABI_ASSERT(offsetof(map_data_t, kernel_version) == 4,
              "map kernel_version offset");
KP_ABI_ASSERT(offsetof(map_data_t, map_offset) == 8,
              "map map_offset offset");
KP_ABI_ASSERT(offsetof(map_data_t, start_offset) == 16,
              "map start_offset offset");
KP_ABI_ASSERT(offsetof(map_data_t, start_size) == 24,
              "map start_size offset");
KP_ABI_ASSERT(offsetof(map_data_t, start_img_size) == 32,
              "map start_img_size offset");
KP_ABI_ASSERT(offsetof(map_data_t, extra_size) == 40,
              "map extra_size offset");
KP_ABI_ASSERT(offsetof(map_data_t, alloc_size) == 48,
              "map alloc_size offset");
KP_ABI_ASSERT(offsetof(map_data_t, kernel_pa) == 56,
              "map kernel_pa offset");
KP_ABI_ASSERT(offsetof(map_data_t, paging_init_relo) == 64,
              "map paging_init_relo offset");
KP_ABI_ASSERT(offsetof(map_data_t, map_symbol) == 72,
              "map map_symbol offset");
KP_ABI_ASSERT(offsetof(map_data_t, va1_bits) == 128,
              "map va1_bits offset");
KP_ABI_ASSERT(offsetof(map_data_t, page_shift) == 136,
              "map page_shift offset");
KP_ABI_ASSERT(sizeof(map_data_t) == 160,
              "map data size changed");

#undef KP_ABI_ASSERT

__attribute__((used))
const uint32_t kp_arm32_abi_layout_check_anchor = 0x32335041u;
