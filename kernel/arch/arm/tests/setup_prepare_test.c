/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "../setup_prepare.h"
#include "../../../base/setup.h"
#include "../../../base/start.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expr); return 1; \
} } while (0)

static int test_plan_outputs_clear_on_failure(void)
{
    map_data_t map;
    kp_arm32_map_memory_plan_t map_plan = {
        .old_start_pa = 1, .reserve_size = 2, .aligned_extra_size = 3,
        .allocation_size = 4, .page_size = 5,
    };
    setup_preset_t setup;
    kp_arm32_start_copy_plan_t copy_plan = {
        .source_offset = 1, .destination_pa = 2, .copy_size = 3,
    };

    memset(&map, 0, sizeof(map));
    map.page_shift = 11; /* Deliberately unsupported by this backend. */
    CHECK(kp_arm32_build_map_memory_plan(&map, &map_plan) == -1);
    CHECK(map_plan.old_start_pa == 0 && map_plan.reserve_size == 0 &&
          map_plan.aligned_extra_size == 0 && map_plan.allocation_size == 0 &&
          map_plan.page_size == 0);

    memset(&setup, 0, sizeof(setup));
    setup.start_offset = -1;
    CHECK(kp_arm32_build_start_copy_plan(&setup, 0, 0, 0, 0,
           &copy_plan) == -1);
    CHECK(copy_plan.source_offset == 0 && copy_plan.destination_pa == 0 &&
          copy_plan.copy_size == 0);
    return 0;
}

static int test_execute_start_copy(void)
{
    uint8_t image[32];
    uint8_t destination[24];
    kp_arm32_start_copy_plan_t plan = {
        .source_offset = 4, .destination_pa = 0x100000,
        .copy_size = 12,
    };
    unsigned int i;

    for (i = 0; i < sizeof(image); ++i)
        image[i] = (uint8_t)(0x40u + i);
    memset(destination, 0xcc, sizeof(destination));
    CHECK(kp_arm32_execute_start_copy(&plan, image, sizeof(image),
                                      destination, sizeof(destination)) == 0);
    for (i = 0; i < 12; ++i)
        CHECK(destination[i] == image[i + 4]);

    /* Reject short destination before changing even its first byte. */
    memset(destination, 0xcc, sizeof(destination));
    CHECK(kp_arm32_execute_start_copy(&plan, image, sizeof(image),
                                      destination, 11) == -1);
    for (i = 0; i < sizeof(destination); ++i)
        CHECK(destination[i] == 0xcc);

    plan.source_offset = 28;
    CHECK(kp_arm32_execute_start_copy(&plan, image, sizeof(image),
                                      destination, sizeof(destination)) == -1);
    plan.source_offset = 4;
    plan.copy_size = 0;
    CHECK(kp_arm32_execute_start_copy(&plan, image, sizeof(image),
                                      destination, sizeof(destination)) == -1);

    /* Backward overlap must preserve the original source bytes. */
    for (i = 0; i < sizeof(image); ++i)
        image[i] = (uint8_t)i;
    plan.source_offset = 0;
    plan.copy_size = 16;
    CHECK(kp_arm32_execute_start_copy(&plan, image, sizeof(image),
                                      image + 4, sizeof(image) - 4) == 0);
    for (i = 0; i < 16; ++i)
        CHECK(image[i + 4] == (uint8_t)i);

    /* Forward overlap must also have memmove semantics. */
    for (i = 0; i < sizeof(image); ++i)
        image[i] = (uint8_t)i;
    plan.source_offset = 4;
    plan.copy_size = 16;
    CHECK(kp_arm32_execute_start_copy(&plan, image, sizeof(image),
                                      image, sizeof(image)) == 0);
    for (i = 0; i < 16; ++i)
        CHECK(image[i] == (uint8_t)(i + 4));

    return 0;
}

int main(void)
{
    CHECK(test_plan_outputs_clear_on_failure() == 0);
    CHECK(test_execute_start_copy() == 0);
    uint64_t out = 0;
    /* Preserve >32-bit LPAE physical addresses through offset arithmetic. */
    CHECK(kp_arm32_phys_addr(0x00000012F0000000ULL, 0x12345678ULL, &out) == 0);
    CHECK(out == 0x0000001302345678ULL);
    CHECK(kp_arm32_phys_addr(0xFFFFFFFFFFFFFFF0ULL, 0x20ULL, &out) == -1);
    CHECK(kp_arm32_u64_sub(0x100000000ULL, 0x1000ULL, &out) == 0);
    CHECK(out == 0xFFFFF000ULL);
    out = 99;
    CHECK(kp_arm32_u64_sub(1, 2, &out) == -1);
    CHECK(out == 0);
    out = 99;
    CHECK(kp_arm32_u64_add(0xFFFFFFFFFFFFFFFFULL, 1, &out) == -1);
    CHECK(out == 0);
    CHECK(kp_arm32_u64_add(1, 2, 0) == -1);
    CHECK(kp_arm32_u64_sub(2, 1, 0) == -1);

    /* start_img_size = kpimg_size - (_kp_start - _link_base). */
    CHECK(kp_arm32_start_image_size(0x900000ULL, 0x810000ULL,
                                    0x800000ULL, &out) == 0);
    CHECK(out == 0x8F0000ULL);
    CHECK(kp_arm32_start_image_size(0x1000, 0x2000, 0x1000, &out) == -1);
    CHECK(kp_arm32_start_image_size(0x1000, 0x0FFF, 0x1000, &out) == -1);
    CHECK(kp_arm32_start_runtime_size(0x810000, 0x830000, &out) == 0);
    CHECK(out == 0x20000);
    out = 99;
    CHECK(kp_arm32_start_runtime_size(0x830000, 0x810000, &out) == -1);
    CHECK(out == 0);
    CHECK(kp_arm32_start_runtime_size(0x810000, 0x810000, &out) == -1);
    CHECK(kp_arm32_start_runtime_size(0x810000, 0x830000, 0) == -1);
    CHECK(kp_arm32_start_runtime_size(0x810000, 0x900001, &out) == 0);
    CHECK(out == 0xF0001);

    CHECK(kp_arm32_start_copy_size(0x8F0000ULL, 0x1234ULL, &out) == 0);
    CHECK(out == 0x8F1234ULL);
    CHECK(kp_arm32_start_copy_size(((uint64_t)~(uint64_t)0), 1, &out) == -1);

    CHECK(kp_arm32_map_backup_size(0x1000, 0x1800, 0x1000, &out) == 0);
    CHECK(out == 0x1000);
    CHECK(kp_arm32_map_backup_size(0x1000, 0x2800, 0x1000, &out) == 0);
    CHECK(out == 0x1800);
    out = 99;
    CHECK(kp_arm32_map_backup_size(0x2000, 0x1000, 0x1000, &out) == -1);
    CHECK(out == 0);
    CHECK(kp_arm32_map_backup_size(0x1000, 0x1800, 0x1000, 0) == -1);


    /* The relocation plan keeps high LPAE physical addresses as integers. */
    {
        setup_preset_t setup = {0};
        kp_arm32_start_copy_plan_t plan = {0};
        setup.kernel_size = 0x22000000;
        setup.start_offset = 0x4000;
        setup.extra_size = 0x200;
        CHECK(kp_arm32_build_start_copy_plan(
                  &setup, 0x00000012F0000000ULL, 0x900000ULL,
                  0x810000ULL, 0x800000ULL, &plan) == 0);
        CHECK(plan.source_offset == 0x810000ULL);
        CHECK(plan.destination_pa == 0x00000012F0004000ULL);
        CHECK(plan.copy_size == 0x8F0200ULL);
        setup.start_offset = -1;
        CHECK(kp_arm32_build_start_copy_plan(
                  &setup, 0, 0x900000, 0x810000, 0x800000, &plan) == -1);
        setup.start_offset = 0x4000;
        setup.kernel_size = 0x8f41ff;
        CHECK(kp_arm32_build_start_copy_plan(
                  &setup, 0x00000012F0000000ULL, 0x900000,
                  0x810000, 0x800000, &plan) == -1);
        setup.kernel_size = 0x22000000;
        CHECK(kp_arm32_build_start_copy_plan(
                  &setup, 0xffffffffffffffffULL - 0x22000000ULL + 1ULL,
                  0x900000, 0x810000, 0x800000, &plan) == -1);
        setup.extra_size = -1;
        CHECK(kp_arm32_build_start_copy_plan(
                  &setup, 0, 0x900000, 0x810000, 0x800000, &plan) == -1);
        setup.extra_size = 0;
        CHECK(kp_arm32_build_start_copy_plan(
                  &setup, 0xFFFFFFFFFFFFFFF0ULL, 0x900000,
                  0x810000, 0x800000, &plan) == -1);
    }

    /* The paging hook reserves the old start image and calculates a
     * page-aligned destination allocation without narrowing high PAs. */
    {
        map_data_t map = {0};
        kp_arm32_map_memory_plan_t plan = {0};
        map.kernel_pa = 0x00000012F0000000ULL;
        map.page_shift = 12;
        map.start_offset = 0x4000;
        map.start_img_size = 0x8F0000;
        map.start_size = 0x20000;
        map.extra_size = 0x200;
        map.alloc_size = 0x3000;
        CHECK(kp_arm32_build_map_memory_plan(&map, &plan) == 0);
        CHECK(plan.old_start_pa == 0x00000012F0004000ULL);
        CHECK(plan.reserve_size == 0x8F0200ULL);
        CHECK(plan.aligned_extra_size == 0x1000ULL);
        CHECK(plan.allocation_size == 0x24000ULL);
        CHECK(plan.page_size == 0x1000ULL);

        map.extra_size = 0;
        CHECK(kp_arm32_build_map_memory_plan(&map, &plan) == 0);
        CHECK(plan.aligned_extra_size == 0);
        map.page_shift = 14;
        CHECK(kp_arm32_build_map_memory_plan(&map, &plan) == -1);
        map.page_shift = 12;
        map.start_offset = -1;
        CHECK(kp_arm32_build_map_memory_plan(&map, &plan) == -1);
        CHECK(plan.old_start_pa == 0 && plan.reserve_size == 0 &&
              plan.aligned_extra_size == 0 && plan.allocation_size == 0 &&
              plan.page_size == 0);
        map.start_offset = 0;
        map.extra_size = -1;
        CHECK(kp_arm32_build_map_memory_plan(&map, &plan) == -1);
        map.extra_size = 0;
        map.start_size = -1;
        CHECK(kp_arm32_build_map_memory_plan(&map, &plan) == -1);
        map.start_size = 0;
        CHECK(kp_arm32_build_map_memory_plan(&map, &plan) == -1);
        map.start_size = 0x900000;
        CHECK(kp_arm32_build_map_memory_plan(&map, &plan) == -1);
        map.start_size = 0x20000;
        map.alloc_size = -1;
        CHECK(kp_arm32_build_map_memory_plan(&map, &plan) == -1);
        map.alloc_size = 0x3000;
        map.start_offset = 0x4000;
        map.kernel_pa = 0xFFFFFFFFFFFFFFF0ULL;
        CHECK(kp_arm32_build_map_memory_plan(&map, &plan) == -1);
        map.kernel_pa = 0xFFFFFFFFFFFF0000ULL;
        map.start_offset = 0;
        CHECK(kp_arm32_build_map_memory_plan(&map, &plan) == -1);
        CHECK(kp_arm32_build_map_memory_plan(&map, 0) == -1);
        map.kernel_pa = 0xFFFFFFFFFFFFF000ULL;
        map.start_offset = 0;
        map.start_img_size = 0x1000;
        map.start_size = 0x800;
        map.extra_size = 1;
        CHECK(kp_arm32_build_map_memory_plan(&map, &plan) == -1);
    }

    /* Metadata staging mirrors the safe, pointer-explicit portion of the
     * original start_prepare path. */
    {
        setup_header_t hdr = { .magic = KP_MAGIC,
                              .config_flags = CONFIG_FLAG_ARM32 };
        setup_preset_t setup = {0};
        start_preset_t start = {0};
        map_data_t map = {0};
        uint32_t paging_init_instruction = 0xe1a00000u;
        uint8_t backup[64];
        for (unsigned int i = 0; i < sizeof(backup); ++i)
            backup[i] = (uint8_t)(i ^ 0x5a);
        setup.kernel_version.major = 6;
        setup.page_shift = 12;
        setup.kallsyms_lookup_name_offset = 0x12345678;
        setup.kernel_size = 0x22000000;
        setup.start_offset = 0x4000;
        setup.extra_size = 0x200;
        setup.map_offset = 0x8000;
        setup.paging_init_offset = 0xabc;
        setup.map_symbol.memblock_reserve_relo = 0x12340000;
        setup.map_max_size = 48;
        setup.sprintf_offset = 0x1122;
        setup.symbol_lookup_anchor_offset = 0x3344;
        setup.kconfig_offset = 0x5566;
        setup.kconfig_size = 0x7788;
        setup.btf_offset = 0x99aa;
        setup.btf_size = 0xbbcc;
        setup.superkey[0] = 0xa5;
        setup.root_superkey[0] = 0x5a;
        setup.patch_config.patch_su_config = 3;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0x00000012F0000000ULL,
                  0x900000ULL, 0x810000ULL, 0x830000ULL, 0x800000ULL,
                  &paging_init_instruction, backup, 32, sizeof(backup)) == 0);
        CHECK(start.header.magic[0] == 'K');
        CHECK(start.kernel_version.major == 6);
        CHECK(start.kernel_pa == 0x00000012F0000000ULL);
        CHECK(start.kallsyms_lookup_name_offset == 0x12345678);
        CHECK(start.kernel_size == 0x22000000);
        CHECK(start.start_offset == 0x4000 && start.extra_size == 0x200);
        CHECK(start.map_offset == 0x8000 && start.map_backup_len == 48);
        CHECK(start.sprintf_offset == 0x1122);
        CHECK(start.symbol_lookup_anchor_offset == 0x3344);
        CHECK(start.kconfig_offset == 0x5566 && start.kconfig_size == 0x7788);
        CHECK(start.btf_offset == 0x99aa && start.btf_size == 0xbbcc);
        CHECK(start.superkey[0] == 0xa5 && start.root_superkey[0] == 0x5a);
        CHECK(start.patch_config.patch_su_config == 3);
        CHECK(start.map_backup[0] == backup[0]);
        CHECK(start.map_backup[47] == backup[47]);
        CHECK(map.kernel_pa == 0x00000012F0000000ULL);
        CHECK(map.kernel_version == 0x06000000u);
        CHECK(map.map_offset == 0x8000);
        CHECK(map.start_offset == 0x4000);
        CHECK(map.start_size == 0x20000);
        CHECK(map.start_img_size == 0x8f0000);
        CHECK(map.extra_size == 0x200);
        CHECK(map.alloc_size == (HOOK_ALLOC_SIZE + MEMORY_ROX_SIZE +
                                 MEMORY_RW_SIZE));
        CHECK(map.paging_init_relo == 0xabc);
        CHECK(map.paging_init_backup == paging_init_instruction);
        CHECK(map.page_shift == 12);
        CHECK(map.map_symbol.memblock_reserve_relo == 0x12340000ULL);

        /* A missing original instruction must reject staging and clear outputs. */
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0x00000012F0000000ULL,
                  0x900000ULL, 0x810000ULL, 0x830000ULL, 0x800000ULL,
                  0, backup, 32, sizeof(backup)) == -1);
        CHECK(start.kernel_pa == 0 && map.kernel_pa == 0 &&
              map.paging_init_backup == 0);

        /* The relocated start image plus extra bytes must fit kernel_size. */
        setup.kernel_size = 0x008f41ff;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0x00000012F0000000ULL,
                  0x900000ULL, 0x810000ULL, 0x830000ULL, 0x800000ULL,
                  &paging_init_instruction, backup, 32, sizeof(backup)) == -1);
        CHECK(start.kernel_pa == 0 && map.kernel_pa == 0);
        setup.kernel_size = 0x22000000;

        /* Reject a physical kernel image whose exclusive end wraps uint64_t. */
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map,
                  0xffffffffffffffffULL - 0x22000000ULL + 1ULL,
                  0x900000ULL, 0x810000ULL, 0x830000ULL, 0x800000ULL,
                  &paging_init_instruction, backup, 32, sizeof(backup)) == -1);
        CHECK(start.kernel_pa == 0 && map.kernel_pa == 0);

        /* A rejected second staging attempt must not expose stale outputs. */
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x1100001, 0x800000, &paging_init_instruction, backup, 32,
                  sizeof(backup)) == -1);
        CHECK(start.kernel_pa == 0 && start.kernel_size == 0 &&
              start.map_backup_len == 0);
        CHECK(map.kernel_pa == 0 && map.start_size == 0 &&
              map.start_img_size == 0 && map.paging_init_relo == 0);

        setup.kallsyms_lookup_name_offset = -1;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32,
                  sizeof(backup)) == -1);
        CHECK(start.kernel_pa == 0 && map.kernel_pa == 0);
        setup.kallsyms_lookup_name_offset = 0x12345678;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32, 32) == -1);
        setup.map_max_size = MAP_MAX_SIZE + 1;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32, sizeof(backup)) == -1);
        setup.map_max_size = -1;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32, sizeof(backup)) == -1);
        setup.map_max_size = 48;
        setup.page_shift = 14;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32, sizeof(backup)) == -1);
        setup.page_shift = 12;
        setup.start_offset = -1;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32, sizeof(backup)) == -1);
        setup.start_offset = 0x4000;
        setup.map_offset = -1;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32, sizeof(backup)) == -1);
        setup.map_offset = 0x8000;
        setup.paging_init_offset = -1;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32, sizeof(backup)) == -1);
        setup.paging_init_offset = 0xabc;

        /* Reject a map backup range that crosses the kernel image boundary. */
        setup.map_offset = setup.kernel_size - 16;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32,
                  sizeof(backup)) == -1);

        /* An exactly-ending backup range is valid; no off-by-one rejection. */
        setup.map_offset = setup.kernel_size - 48;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32,
                  sizeof(backup)) == 0);
        setup.map_offset = 0x8001;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32,
                  sizeof(backup)) == -1);
        setup.map_offset = 0x8000;

        /* The patched paging_init instruction must be aligned and in-range. */
        setup.paging_init_offset = setup.kernel_size - 2;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32,
                  sizeof(backup)) == -1);
        setup.paging_init_offset = 0xabd;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32,
                  sizeof(backup)) == -1);
        setup.paging_init_offset = 0xabc;

        setup.kernel_size = -1;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32, sizeof(backup)) == -1);
        setup.kernel_size = 0x22000000;
        setup.sprintf_offset = -1;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32, sizeof(backup)) == -1);
        setup.sprintf_offset = 0x1122;
        setup.symbol_lookup_anchor_offset = -1;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32, sizeof(backup)) == -1);
        setup.symbol_lookup_anchor_offset = 0x3344;
        setup.kconfig_offset = -1;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32, sizeof(backup)) == -1);
        setup.kconfig_offset = 0x5566;
        setup.kconfig_size = -1;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32, sizeof(backup)) == -1);
        setup.kconfig_size = 0x7788;
        setup.btf_offset = -1;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32, sizeof(backup)) == -1);
        setup.btf_offset = 0x99aa;
        setup.btf_size = -1;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32, sizeof(backup)) == -1);
        setup.btf_size = 0xbbcc;
        setup.extra_size = -1;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32, sizeof(backup)) == -1);
        start.kernel_pa = 0x1234;
        map.kernel_pa = 0x5678;
        CHECK(kp_arm32_prepare_start_metadata(
                  0, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32, sizeof(backup)) == -1);
        CHECK(start.kernel_pa == 0 && map.kernel_pa == 0);

        /* Reject wrong magic and wrong-architecture payloads before staging. */
        hdr.magic[0] = 'X';
        start.kernel_pa = 0x1234;
        map.kernel_pa = 0x5678;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32,
                  sizeof(backup)) == -1);
        CHECK(start.kernel_pa == 0 && map.kernel_pa == 0);
        hdr.magic[0] = 'K';
        hdr.config_flags = CONFIG_FLAG_X86_64;
        CHECK(kp_arm32_prepare_start_metadata(
                  &hdr, &setup, &start, &map, 0, 0x900000,
                  0x810000, 0x830000, 0x800000, &paging_init_instruction, backup, 32,
                  sizeof(backup)) == -1);
        CHECK(start.kernel_pa == 0 && map.kernel_pa == 0);
        hdr.config_flags = CONFIG_FLAG_ARM32;
    }

    puts("ARM32 setup preparation helpers: PASS");
    return 0;
}
