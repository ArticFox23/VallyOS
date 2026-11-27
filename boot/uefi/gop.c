#include "gop.h"

static efi_guid graphics_output_guid = {
    0x9042a9de, 0x23dc, 0x4a38,
    { 0x96, 0xfb, 0x7a, 0xde, 0xd0, 0x80, 0x51, 0x6a }
};

efi_status efi_locate_gop(efi_system_table *system_table, efi_graphics_output_protocol **gop) {
    if (!system_table || !system_table->boot_services ||
        !system_table->boot_services->locate_protocol || !gop) return 1;
    return system_table->boot_services->locate_protocol(
        &graphics_output_guid, 0, (void **)gop);
}
