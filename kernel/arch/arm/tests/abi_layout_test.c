/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Temporary compiler-derived AAPCS32 layout probe for the shared image ABI. */
#include <stddef.h>
#include <stdint.h>
#include <preset.h>
#include "setup.h"
#include "start.h"

_Static_assert(sizeof(void *) == 4, "this test must use a 32-bit ABI");
_Static_assert(sizeof(setup_header_t) == KP_HEADER_SIZE, "setup header ABI");

#define ABI_OFFSET(name, type, member) const unsigned char name[offsetof(type, member) + 1]
#define ABI_SIZE(name, type) const unsigned char name[sizeof(type)]

ABI_OFFSET(abi_setup_kimg_size, setup_preset_t, kimg_size);
ABI_OFFSET(abi_setup_map_symbol, setup_preset_t, map_symbol);
ABI_OFFSET(abi_setup_header_backup, setup_preset_t, header_backup);
ABI_OFFSET(abi_setup_superkey, setup_preset_t, superkey);
ABI_OFFSET(abi_setup_root_superkey, setup_preset_t, root_superkey);
ABI_OFFSET(abi_setup_patch_config, setup_preset_t, patch_config);
ABI_OFFSET(abi_setup_additional, setup_preset_t, additional);
ABI_SIZE(abi_setup_size, setup_preset_t);

ABI_OFFSET(abi_start_kernel_version, start_preset_t, kernel_version);
ABI_OFFSET(abi_start_kallsyms, start_preset_t, kallsyms_lookup_name_offset);
ABI_OFFSET(abi_start_map_backup_len, start_preset_t, map_backup_len);
ABI_OFFSET(abi_start_map_backup, start_preset_t, map_backup);
ABI_OFFSET(abi_start_superkey, start_preset_t, superkey);
ABI_OFFSET(abi_start_root_superkey, start_preset_t, root_superkey);
ABI_OFFSET(abi_start_patch_config, start_preset_t, patch_config);
ABI_SIZE(abi_start_size, start_preset_t);

ABI_OFFSET(abi_map_map_offset, map_data_t, map_offset);
ABI_OFFSET(abi_map_kernel_pa, map_data_t, kernel_pa);
ABI_OFFSET(abi_map_map_symbol, map_data_t, map_symbol);
ABI_OFFSET(abi_map_va1_bits, map_data_t, va1_bits);
ABI_SIZE(abi_map_size, map_data_t);

typedef int (*arm32_start_abi_t)(uint64_t kimage_voffset, uint64_t linear_voffset);
_Static_assert(sizeof(arm32_start_abi_t) == 4, "AAPCS32 function pointer size");
