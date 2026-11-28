#include "boot_info.h"
#include "../boot/uefi/gop.h"

#define EFI_BUFFER_TOO_SMALL 0x8000000000000005ULL
#define EFI_INVALID_PARAMETER 0x8000000000000002ULL
#define EFI_MEMORY_TYPE_LOADER_DATA 2
#define GOP_PIXEL_BGR 0
#define GOP_PIXEL_RGB 1

static void halt_cpu(void) {
    for (;;) __asm__ volatile ("hlt");
}

static efi_status prepare_handoff(efi_system_table *st, void *image, vally_boot_info *info) {
    efi_boot_services *bs = st->boot_services;
    if (!bs || !bs->get_memory_map || !bs->allocate_pool || !bs->exit_boot_services) return 1;

    usize map_size = 0, key = 0, descriptor_size = 0;
    u32 descriptor_version = 0;
    efi_status status = bs->get_memory_map(&map_size, 0, &key, &descriptor_size, &descriptor_version);
    if (status != EFI_BUFFER_TOO_SMALL || descriptor_size == 0) return status;

    map_size += descriptor_size * 2;
    void *map = 0;
    status = bs->allocate_pool(EFI_MEMORY_TYPE_LOADER_DATA, map_size, &map);
    if (status || !map) return status ? status : 1;

    for (u32 attempt = 0; attempt < 3; ++attempt) {
        usize actual_size = map_size;
        status = bs->get_memory_map(&actual_size, map, &key, &descriptor_size, &descriptor_version);
        if (status) return status;
        info->memory_map.buffer = (vally_u64)map;
        info->memory_map.size = actual_size;
        info->memory_map.descriptor_size = descriptor_size;
        info->memory_map.descriptor_version = descriptor_version;
        status = bs->exit_boot_services(image, key);
        if (status == 0) return 0;
        if (status != EFI_INVALID_PARAMETER) halt_cpu();
    }
    halt_cpu();
    return 1;
}

efi_status EFIAPI efi_main(void *image_handle, efi_system_table *system_table) {
    efi_graphics_output_protocol *gop = 0;
    efi_status status = efi_locate_gop(system_table, &gop);
    if (status || !gop || !gop->mode || !gop->mode->info) return status ? status : 1;
    if (gop->mode->info->pixel_format != GOP_PIXEL_BGR &&
        gop->mode->info->pixel_format != GOP_PIXEL_RGB) return 1;

    vally_boot_info boot_info = {
        .magic = VALLY_BOOT_INFO_MAGIC,
        .version = VALLY_BOOT_INFO_VERSION,
        .structure_size = sizeof(vally_boot_info),
        .framebuffer = {
            .base_address = gop->mode->framebuffer_base,
            .buffer_size = gop->mode->framebuffer_size,
            .width = gop->mode->info->horizontal_resolution,
            .height = gop->mode->info->vertical_resolution,
            .pixels_per_scanline = gop->mode->info->pixels_per_scanline,
            .pixel_format = gop->mode->info->pixel_format
        }
    };
    status = prepare_handoff(system_table, image_handle, &boot_info);
    if (status) return status;
    kernel_main(&boot_info);
    halt_cpu();
    return 1;
}
