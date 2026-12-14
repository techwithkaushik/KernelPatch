/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Verify that the shared on-image structures retain their ABI on AAPCS32. */
#include <stddef.h>
#include <stdint.h>
#include "kernel/include/preset.h"
#include "kernel/base/setup.h"
#include "kernel/base/start.h"

_Static_assert(sizeof(void *) == 4, "this test must use a 32-bit ABI");
_Static_assert(_Alignof(uint64_t) == 8, "AAPCS32 double-word alignment");
_Static_assert(sizeof(setup_header_t) == KP_HEADER_SIZE, "setup header ABI");

_Static_assert(offsetof(setup_preset_t, kimg_size) == 8, "setup.kimg_size");
_Static_assert(offsetof(setup_preset_t, map_symbol) == 104, "setup.map_symbol");
_Static_assert(offsetof(setup_preset_t, header_backup) == 160, "setup.header_backup");
_Static_assert(offsetof(setup_preset_t, superkey) == 168, "setup.superkey");
_Static_assert(offsetof(setup_preset_t, root_superkey) == 232, "setup.root_superkey");
_Static_assert(offsetof(setup_preset_t, patch_config) == 328, "setup.patch_config");
_Static_assert(offsetof(setup_preset_t, additional) == 840, "setup.additional");
_Static_assert(sizeof(setup_preset_t) == 1352, "setup preset size");

_Static_assert(offsetof(start_preset_t, kernel_version) == 64, "start.kernel_version");
_Static_assert(offsetof(start_preset_t, kallsyms_lookup_name_offset) == 72, "start.kallsyms");
_Static_assert(offsetof(start_preset_t, map_backup_len) == 168, "start.map_backup_len");
_Static_assert(offsetof(start_preset_t, map_backup) == 176, "start.map_backup");
_Static_assert(offsetof(start_preset_t, superkey) == 4272, "start.superkey");
_Static_assert(offsetof(start_preset_t, root_superkey) == 4336, "start.root_superkey");
_Static_assert(offsetof(start_preset_t, patch_config) == 4368, "start.patch_config");
_Static_assert(sizeof(start_preset_t) == 4880, "start preset size");

_Static_assert(offsetof(map_data_t, map_offset) == 8, "map.map_offset");
_Static_assert(offsetof(map_data_t, kernel_pa) == 56, "map.kernel_pa");
_Static_assert(offsetof(map_data_t, map_symbol) == 72, "map.map_symbol");
_Static_assert(offsetof(map_data_t, va1_bits) == 128, "map.va1_bits");
_Static_assert(sizeof(map_data_t) == 160, "map data size");

typedef int (*arm32_start_abi_t)(uint64_t kimage_voffset, uint64_t linear_voffset);
_Static_assert(sizeof(arm32_start_abi_t) == 4, "AAPCS32 function pointer size");
