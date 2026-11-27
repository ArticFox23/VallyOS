#include "console.h"

static const vally_theme welcome_theme = {
    .foreground = 0x0f,
    .background = 0x01
};

efi_status EFIAPI efi_main(
    void *image_handle,
    efi_system_table *system_table
) {
    (void)image_handle;

    console_apply_theme(system_table, &welcome_theme);
    console_clear(system_table);
    console_write(system_table, L"\r\n");
    console_write(system_table, L"  V A L L Y O S\r\n");
    console_write(system_table, L"  Boot manager 0.1.0\r\n\r\n");
    console_write(system_table, L"  Welcome. The system firmware started VallyOS.\r\n");
    console_write(system_table, L"  This is the first themed startup screen.\r\n\r\n");
    console_write(system_table, L"  Theme: Midnight blue\r\n");
    console_write(system_table, L"  Screen themes are selected by each screen.\r\n\r\n");
    console_write(system_table, L"  Kernel loading is not available yet.\r\n");

    return 0;
}
