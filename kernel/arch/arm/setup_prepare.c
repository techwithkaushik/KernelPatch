/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "setup_prepare.h"

#define KP_ARM32_U64_MAX ((uint64_t)~(uint64_t)0)

int kp_arm32_u64_add(uint64_t a, uint64_t b, uint64_t *result)
{
    if (!result)
        return -1;
    *result = 0;
    if (b > KP_ARM32_U64_MAX - a)
        return -1;
    *result = a + b;
    return 0;
}

int kp_arm32_u64_sub(uint64_t a, uint64_t b, uint64_t *result)
{
    if (!result)
        return -1;
    *result = 0;
    if (a < b)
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
    if (!result)
        return -1;
    *result = 0;
    if (kp_arm32_u64_sub(kp_start, link_base, &image_offset))
        return -1;
    /* A zero-byte start image cannot provide an entry stub to relocate. */
    if (image_offset >= kpimg_size)
        return -1;
    return kp_arm32_u64_sub(kpimg_size, image_offset, result);
}

int kp_arm32_start_runtime_size(uint64_t kp_start, uint64_t kp_end,
                                uint64_t *result)
{
    if (!result)
        return -1;
    *result = 0;
    if (kp_end <= kp_start)
        return -1;
    *result = kp_end - kp_start;
    return 0;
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
    if (!result)
        return -1;
    *result = 0;
    if (kp_arm32_u64_sub(map_end, map_start, &map_size))
        return -1;
    *result = map_size > map_max_size ? map_size : map_max_size;
    return 0;
}

/*
 * Mirror the size/address arithmetic performed by the paging_init hook,
 * but keep it independent of ARM64 translation-table implementation.
 * ARMv7 Linux uses 4 KiB base pages for both short-descriptor and LPAE.
 */
int kp_arm32_build_map_memory_plan(const map_data_t *map,
                                   kp_arm32_map_memory_plan_t *plan)
{
    uint64_t old_start_pa, old_start_end_pa, reserve_size;
    uint64_t aligned_extra, rounded_extra, allocation_size, page_size;

    if (plan) {
        plan->old_start_pa = 0;
        plan->reserve_size = 0;
        plan->aligned_extra_size = 0;
        plan->allocation_size = 0;
        plan->page_size = 0;
    }
    if (!map || !plan || map->page_shift != 12 ||
        map->start_size <= 0 || map->start_img_size <= 0 ||
        map->start_size > map->start_img_size ||
        map->start_offset < 0 || map->extra_size < 0 ||
        map->alloc_size < 0)
        return -1;

    /* This backend currently targets ARMv7 Linux 4 KiB base pages only. */
    page_size = 1ULL << map->page_shift;

    if (kp_arm32_u64_add(map->kernel_pa, (uint64_t)map->start_offset,
                         &old_start_pa) ||
        kp_arm32_u64_add((uint64_t)map->start_img_size,
                         (uint64_t)map->extra_size, &reserve_size) ||
        kp_arm32_u64_add((uint64_t)map->extra_size, page_size - 1,
                         &rounded_extra))
        return -1;

    if (kp_arm32_u64_add(old_start_pa, reserve_size, &old_start_end_pa))
        return -1;

    aligned_extra = rounded_extra & ~(page_size - 1);
    if (kp_arm32_u64_add((uint64_t)map->start_size, aligned_extra,
                         &allocation_size) ||
        kp_arm32_u64_add(allocation_size, (uint64_t)map->alloc_size,
                         &allocation_size))
        return -1;

    (void)old_start_end_pa; /* Validated exclusive end of the reserved range. */
    plan->old_start_pa = old_start_pa;
    plan->reserve_size = reserve_size;
    plan->aligned_extra_size = aligned_extra;
    plan->allocation_size = allocation_size;
    plan->page_size = page_size;
    return 0;
}

/* Freestanding byte copy: this runs before the normal runtime is available. */
static void kp_arm32_copy_bytes(void *destination, const void *source,
                                uint64_t size)
{
    volatile uint8_t *dst = (volatile uint8_t *)destination;
    const volatile uint8_t *src = (const volatile uint8_t *)source;
    for (uint64_t i = 0; i < size; ++i)
        dst[i] = src[i];
}

/* Clear staged output without relying on libc before runtime setup. */
static void kp_arm32_zero_bytes(void *destination, uint64_t size)
{
    volatile uint8_t *dst = (volatile uint8_t *)destination;
    for (uint64_t i = 0; i < size; ++i)
        dst[i] = 0;
}

static int kp_arm32_validate_payload_header(const setup_header_t *header)
{
    static const char expected_magic[MAGIC_LEN] = KP_MAGIC;

    if (!header)
        return -1;
    for (uint32_t i = 0; i < MAGIC_LEN; ++i) {
        if (header->magic[i] != expected_magic[i])
            return -1;
    }

    /* Never stage metadata from a payload built for another architecture. */
    if ((header->config_flags & CONFIG_FLAG_ARM32) == 0u ||
        (header->config_flags & CONFIG_FLAG_X86_64) != 0u)
        return -1;
    return 0;
}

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
                                    uint64_t map_backup_available)
{
    uint64_t backup_size, start_image_size, start_copy_size, runtime_size;
    uint64_t kp_end_image_offset, map_backup_end, paging_init_end;
    uint64_t kernel_pa_end, start_copy_end;

    /*
     * Treat start/map as output structures. Clear whichever outputs are
     * available even when another required input pointer is invalid.
     */
    if (start)
        kp_arm32_zero_bytes(start, sizeof(*start));
    if (map)
        kp_arm32_zero_bytes(map, sizeof(*map));
    if (!header || !setup || !start || !map ||
        !paging_init_instruction_source || !map_backup_source ||
        kp_arm32_validate_payload_header(header) != 0)
        return -1;

    /*
     * These fields are signed in the shared on-disk ABI. Reject negative
     * sizes before widening them to uint64_t, and keep values representable
     * when they are written back to int64_t fields.
     */
    if (setup->page_shift != 12 || setup->map_max_size < 0 ||
        setup->extra_size < 0 || setup->kernel_size < 0 ||
        setup->kallsyms_lookup_name_offset < 0 ||
        setup->start_offset < 0 || setup->map_offset < 0 ||
        setup->paging_init_offset < 0 || setup->sprintf_offset < 0 ||
        setup->symbol_lookup_anchor_offset < 0 ||
        setup->kconfig_offset < 0 || setup->kconfig_size < 0 ||
        setup->btf_offset < 0 || setup->btf_size < 0)
        return -1;
    /*
     * The map backup is copied from kernel_pa + map_offset, and paging_init
     * is patched in-place at its four-byte instruction. Validate both
     * kernel-relative ranges before any metadata or backup bytes are copied.
     * map_offset follows the shared MAP_ALIGN contract.
     */
    if (setup->kernel_size == 0 ||
        kp_arm32_u64_add(kernel_pa, (uint64_t)setup->kernel_size,
                         &kernel_pa_end) ||
        ((uint64_t)setup->map_offset & (MAP_ALIGN - 1u)) != 0u ||
        ((uint64_t)setup->paging_init_offset & 3u) != 0u ||
        kp_arm32_map_backup_size(0, map_size,
                                 (uint64_t)setup->map_max_size,
                                 &backup_size) ||
        backup_size > MAP_MAX_SIZE ||
        backup_size > map_backup_available ||
        backup_size > ((uint64_t)~(uint64_t)0 >> 1) ||
        kp_arm32_u64_add((uint64_t)setup->map_offset, backup_size,
                         &map_backup_end) ||
        map_backup_end > (uint64_t)setup->kernel_size ||
        kp_arm32_u64_add((uint64_t)setup->paging_init_offset, 4u,
                         &paging_init_end) ||
        paging_init_end > (uint64_t)setup->kernel_size)
        return -1;
    if (kp_arm32_start_image_size(kpimg_size, kp_start_offset,
                                  link_base, &start_image_size) ||
        kp_arm32_start_runtime_size(kp_start_offset, kp_end_offset,
                                    &runtime_size) ||
        kp_arm32_u64_sub(kp_end_offset, link_base, &kp_end_image_offset) ||
        kp_end_image_offset > kpimg_size ||
        runtime_size > start_image_size ||
        runtime_size > ((uint64_t)~(uint64_t)0 >> 1) ||
        start_image_size > ((uint64_t)~(uint64_t)0 >> 1) ||
        kp_arm32_start_copy_size(start_image_size,
                                 (uint64_t)setup->extra_size,
                                 &start_copy_size) ||
        start_copy_size > ((uint64_t)~(uint64_t)0 >> 1) ||
        kp_arm32_u64_add((uint64_t)setup->start_offset, start_copy_size,
                         &start_copy_end) ||
        start_copy_end > (uint64_t)setup->kernel_size)
        return -1;

    (void)kernel_pa_end; /* Validate the complete physical kernel image range. */

    kp_arm32_copy_bytes(&start->header, header, KP_HEADER_SIZE);
    start->kernel_version = setup->kernel_version;
    start->kallsyms_lookup_name_offset = setup->kallsyms_lookup_name_offset;
    start->kernel_size = setup->kernel_size;
    start->start_offset = setup->start_offset;
    start->extra_size = setup->extra_size;
    start->kernel_pa = kernel_pa;
    start->map_offset = setup->map_offset;
    start->sprintf_offset = setup->sprintf_offset;
    start->symbol_lookup_anchor_offset = setup->symbol_lookup_anchor_offset;
    start->kconfig_offset = setup->kconfig_offset;
    start->kconfig_size = setup->kconfig_size;
    start->btf_offset = setup->btf_offset;
    start->btf_size = setup->btf_size;
    start->map_backup_len = (int64_t)backup_size;

    kp_arm32_copy_bytes(start->superkey, setup->superkey, SUPER_KEY_LEN);
    kp_arm32_copy_bytes(start->root_superkey, setup->root_superkey,
                        ROOT_SUPER_KEY_HASH_LEN);
    kp_arm32_copy_bytes(&start->patch_config, &setup->patch_config,
                        PATCH_CONFIG_LEN);
    kp_arm32_copy_bytes(start->map_backup, map_backup_source, backup_size);

    /*
     * Stage the architecture-independent fields consumed by map_prepare().
     * The ARM32 map backend can then focus on translation-table operations
     * without having to reinterpret the packed setup preset.
     */
    map->kernel_pa = kernel_pa;
    /* ARMv7 Linux page-table backend is explicitly 4 KiB granule. */
    map->page_shift = 12;
    kp_arm32_copy_bytes(&map->kernel_version, &setup->kernel_version,
                        sizeof(map->kernel_version));
    map->map_offset = setup->map_offset;
    map->start_offset = setup->start_offset;
    /* Runtime code/data extent is _kp_end - _kp_start, not the
     * relocated image tail (_kpimg_size - (_kp_start - _link_base)). */
    map->start_size = (int64_t)runtime_size;
    map->start_img_size = (int64_t)start_image_size;
    map->extra_size = setup->extra_size;
    map->alloc_size = (int64_t)(HOOK_ALLOC_SIZE + MEMORY_ROX_SIZE +
                                MEMORY_RW_SIZE);
    map->paging_init_relo = (uint64_t)setup->paging_init_offset;
    /* Preserve the original ARM instruction so the paging hook can restore it. */
    kp_arm32_copy_bytes(&map->paging_init_backup,
                        paging_init_instruction_source,
                        sizeof(map->paging_init_backup));
    kp_arm32_copy_bytes(&map->map_symbol, &setup->map_symbol,
                        MAP_SYMBOL_SIZE);
    return 0;
}

/*
 * Build, but do not execute, the start-image relocation. AAPCS32 pointers
 * cannot represent all LPAE physical addresses, so retain the destination
 * as uint64_t and leave mapping/copy execution to the architecture bootstrap.
 */
int kp_arm32_build_start_copy_plan(const setup_preset_t *setup,
                                   uint64_t kernel_pa,
                                   uint64_t kpimg_size,
                                   uint64_t kp_start_offset,
                                   uint64_t link_base,
                                   kp_arm32_start_copy_plan_t *plan)
{
    uint64_t image_size, copy_size, destination, destination_end, source_end;
    uint64_t kernel_end, image_end;

    if (plan) {
        plan->source_offset = 0;
        plan->destination_pa = 0;
        plan->copy_size = 0;
    }
    if (!setup || !plan || setup->kernel_size <= 0 ||
        setup->start_offset < 0 || setup->extra_size < 0)
        return -1;
    if (kp_arm32_start_image_size(kpimg_size, kp_start_offset, link_base,
                                  &image_size) ||
        kp_arm32_start_copy_size(image_size, (uint64_t)setup->extra_size,
                                 &copy_size) ||
        kp_arm32_u64_add(kernel_pa, (uint64_t)setup->kernel_size,
                         &kernel_end) ||
        kp_arm32_u64_add((uint64_t)setup->start_offset, copy_size,
                         &image_end) ||
        image_end > (uint64_t)setup->kernel_size ||
        kp_arm32_u64_add(kernel_pa, (uint64_t)setup->start_offset,
                         &destination) ||
        kp_arm32_u64_add(destination, copy_size, &destination_end) ||
        kp_arm32_u64_add(kp_start_offset, copy_size, &source_end))
        return -1;

    (void)kernel_end;
    (void)destination_end;
    (void)source_end;
    plan->source_offset = kp_start_offset;
    plan->destination_pa = destination;
    plan->copy_size = copy_size;
    return 0;
}

/*
 * Execute the relocation only after the caller has mapped the source image
 * and destination physical range. All bounds and pointer-wrap checks happen
 * before the first store. Volatile byte accesses keep this freestanding and
 * avoid compiler-generated memcpy calls into an unavailable runtime.
 */
int kp_arm32_execute_start_copy(const kp_arm32_start_copy_plan_t *plan,
                                const void *image_base, uint64_t image_size,
                                void *destination, uint64_t destination_size)
{
    uintptr_t source_address, destination_address;
    uint64_t source_end, destination_end;
    const volatile uint8_t *source;
    volatile uint8_t *dest;

    if (!plan || !image_base || !destination || plan->copy_size == 0 ||
        plan->source_offset > image_size ||
        kp_arm32_u64_add(plan->source_offset, plan->copy_size, &source_end) ||
        source_end > image_size || plan->copy_size > destination_size ||
        plan->copy_size > (uint64_t)(uintptr_t)~(uintptr_t)0)
        return -1;

    source_address = (uintptr_t)image_base;
    destination_address = (uintptr_t)destination;
    if (plan->source_offset > (uint64_t)((uintptr_t)~(uintptr_t)0) ||
        source_address > (uintptr_t)~(uintptr_t)0 - (uintptr_t)plan->source_offset)
        return -1;
    source_address += (uintptr_t)plan->source_offset;
    if (source_address > (uintptr_t)~(uintptr_t)0 - (uintptr_t)plan->copy_size ||
        destination_address > (uintptr_t)~(uintptr_t)0 - (uintptr_t)plan->copy_size)
        return -1;
    destination_end = (uint64_t)destination_address + plan->copy_size;
    (void)destination_end;

    source = (const volatile uint8_t *)source_address;
    dest = (volatile uint8_t *)destination_address;

    /* memmove direction is selected using validated, non-wrapping intervals. */
    if (destination_address > source_address &&
        destination_address - source_address < plan->copy_size) {
        uint64_t i = plan->copy_size;
        while (i != 0) {
            --i;
            dest[i] = source[i];
        }
    } else {
        uint64_t i;
        for (i = 0; i < plan->copy_size; ++i)
            dest[i] = source[i];
    }
    return 0;
}
