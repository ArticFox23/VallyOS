#include "console.h"
#include "loader.h"

#define EFI_NOT_READY 0x8000000000000006ULL

static void wait_for_key(efi_system_table *st) {
    efi_input_key key;
    for (;;) {
        efi_status status = console_read_key(st, &key);
        if (status != EFI_NOT_READY) return;
        if (console_wait_for_key(st) != 0) return;
    }
}

static void show_error(efi_system_table *st) {
    static const vally_theme theme = { .foreground = 0x0f, .background = 0x01 };
    console_apply_theme(st, &theme);
    console_clear(st);
    console_write(st, L"\r\n  V A L L Y O S  -  Vally Boot Manager\r\n\r\n");
    console_write(st, L"  The kernel could not start. Check EFI/VALLYOS/KERNEL.EFI.\r\n");
    console_write(st, L"  Press any key to return to firmware.\r\n");
    wait_for_key(st);
}

efi_status EFIAPI efi_main(void *image_handle, efi_system_table *system_table) {
    efi_status status = boot_start_kernel(image_handle, system_table);
    if (status != 0) show_error(system_table);
    return status;
}
