/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * AAPCS32 ABI checks for structures shared with the setup/boot assembly.
 * Keep these values in sync with the layout consumed by the image builder.
 */
#include <stddef.h>
#include <stdint.h>
#include <preset.h>
#include "setup.h"
#include "start.h"

#define ABI_ASSERT_SIZE(type, expected) \
    _Static_assert(sizeof(type) == (expected), #type " size ABI")
#define ABI_ASSERT_OFFSET(type, member, expected) \
    _Static_assert(__builtin_offsetof(type, member) == (expected), \
                   #type "." #member " offset ABI")

_Static_assert(sizeof(void *) == 4, "this test must use a 32-bit ABI");
_Static_assert(sizeof(uintptr_t) == 4, "AAPCS32 uintptr_t width");
_Static_assert(sizeof(uint64_t) == 8, "uint64_t width");
_Static_assert(_Alignof(uint64_t) == 8, "AAPCS32 uint64_t alignment");
_Static_assert(sizeof(setup_header_t) == KP_HEADER_SIZE, "setup header ABI");

/* setup_preset_t: offsets read by setup1.S/startup code. */
ABI_ASSERT_OFFSET(setup_preset_t, kernel_version, 0);
ABI_ASSERT_OFFSET(setup_preset_t, kimg_size, 8);
ABI_ASSERT_OFFSET(setup_preset_t, kpimg_size, 16);
ABI_ASSERT_OFFSET(setup_preset_t, kernel_size, 24);
ABI_ASSERT_OFFSET(setup_preset_t, page_shift, 32);
ABI_ASSERT_OFFSET(setup_preset_t, setup_offset, 40);
ABI_ASSERT_OFFSET(setup_preset_t, start_offset, 48);
ABI_ASSERT_OFFSET(setup_preset_t, extra_size, 56);
ABI_ASSERT_OFFSET(setup_preset_t, map_offset, 64);
ABI_ASSERT_OFFSET(setup_preset_t, map_max_size, 72);
ABI_ASSERT_OFFSET(setup_preset_t, kallsyms_lookup_name_offset, 80);
ABI_ASSERT_OFFSET(setup_preset_t, paging_init_offset, 88);
ABI_ASSERT_OFFSET(setup_preset_t, printk_offset, 96);
ABI_ASSERT_OFFSET(setup_preset_t, map_symbol, 104);
ABI_ASSERT_OFFSET(setup_preset_t, header_backup, 160);
ABI_ASSERT_OFFSET(setup_preset_t, superkey, 168);
ABI_ASSERT_OFFSET(setup_preset_t, root_superkey, 232);
ABI_ASSERT_OFFSET(setup_preset_t, sprintf_offset, 264);
ABI_ASSERT_OFFSET(setup_preset_t, symbol_lookup_anchor_offset, 272);
ABI_ASSERT_OFFSET(setup_preset_t, kconfig_offset, 280);
ABI_ASSERT_OFFSET(setup_preset_t, kconfig_size, 288);
ABI_ASSERT_OFFSET(setup_preset_t, btf_offset, 296);
ABI_ASSERT_OFFSET(setup_preset_t, btf_size, 304);
ABI_ASSERT_OFFSET(setup_preset_t, patch_config, 328);
ABI_ASSERT_OFFSET(setup_preset_t, additional, 840);
ABI_ASSERT_SIZE(setup_preset_t, 1352);

/* start_preset_t: includes the 8-byte aligned version slot. */
ABI_ASSERT_OFFSET(start_preset_t, header, 0);
ABI_ASSERT_OFFSET(start_preset_t, kernel_version, 64);
ABI_ASSERT_OFFSET(start_preset_t, kallsyms_lookup_name_offset, 72);
ABI_ASSERT_OFFSET(start_preset_t, kernel_size, 80);
ABI_ASSERT_OFFSET(start_preset_t, start_offset, 88);
ABI_ASSERT_OFFSET(start_preset_t, extra_size, 96);
ABI_ASSERT_OFFSET(start_preset_t, kernel_pa, 104);
ABI_ASSERT_OFFSET(start_preset_t, map_offset, 112);
ABI_ASSERT_OFFSET(start_preset_t, sprintf_offset, 120);
ABI_ASSERT_OFFSET(start_preset_t, symbol_lookup_anchor_offset, 128);
ABI_ASSERT_OFFSET(start_preset_t, kconfig_offset, 136);
ABI_ASSERT_OFFSET(start_preset_t, kconfig_size, 144);
ABI_ASSERT_OFFSET(start_preset_t, btf_offset, 152);
ABI_ASSERT_OFFSET(start_preset_t, btf_size, 160);
ABI_ASSERT_OFFSET(start_preset_t, map_backup_len, 168);
ABI_ASSERT_OFFSET(start_preset_t, map_backup, 176);
ABI_ASSERT_OFFSET(start_preset_t, superkey, 4272);
ABI_ASSERT_OFFSET(start_preset_t, root_superkey, 4336);
ABI_ASSERT_OFFSET(start_preset_t, patch_config, 4368);
ABI_ASSERT_SIZE(start_preset_t, 4880);

/* map_data_t: the first two words are 32-bit, then 64-bit aligned. */
ABI_ASSERT_OFFSET(map_data_t, paging_init_backup, 0);
ABI_ASSERT_OFFSET(map_data_t, kernel_version, 4);
ABI_ASSERT_OFFSET(map_data_t, map_offset, 8);
ABI_ASSERT_OFFSET(map_data_t, start_offset, 16);
ABI_ASSERT_OFFSET(map_data_t, start_size, 24);
ABI_ASSERT_OFFSET(map_data_t, start_img_size, 32);
ABI_ASSERT_OFFSET(map_data_t, extra_size, 40);
ABI_ASSERT_OFFSET(map_data_t, alloc_size, 48);
ABI_ASSERT_OFFSET(map_data_t, kernel_pa, 56);
ABI_ASSERT_OFFSET(map_data_t, paging_init_relo, 64);
ABI_ASSERT_OFFSET(map_data_t, map_symbol, 72);
ABI_ASSERT_OFFSET(map_data_t, va1_bits, 128);
ABI_ASSERT_OFFSET(map_data_t, page_shift, 136);
ABI_ASSERT_OFFSET(map_data_t, kimage_voffset, 144);
ABI_ASSERT_OFFSET(map_data_t, linear_voffset, 152);
ABI_ASSERT_SIZE(map_data_t, 160);

typedef int (*arm32_start_abi_t)(uint64_t kimage_voffset,
                                 uint64_t linear_voffset);
_Static_assert(sizeof(arm32_start_abi_t) == 4,
               "AAPCS32 function pointer size");
