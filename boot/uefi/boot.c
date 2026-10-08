#include "console.h"

efi_status EFIAPI efi_main(
    void *image_handle,
    efi_system_table *system_table
) {
    (void)image_handle;

    console_write(system_table, L"VALLY\r\n");
    console_write(system_table, L"Boot Manager 0.0.1\r\n");

    return 0;
}