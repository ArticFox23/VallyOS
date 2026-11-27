#include "console.h"

static const vally_theme screen_themes[] = {
    { .foreground = 0x0f, .background = 0x01 },
    { .foreground = 0x00, .background = 0x07 },
    { .foreground = 0x0e, .background = 0x00 }
};

static const efi_char16 *theme_names[] = {
    L"Midnight blue",
    L"Soft light",
    L"Warm amber"
};

static void show_welcome(efi_system_table *system_table, u32 theme_index) {
    console_apply_theme(system_table, &screen_themes[theme_index]);
    console_clear(system_table);
    console_write(system_table, L"\r\n");
    console_write(system_table, L"  V A L L Y O S\r\n");
    console_write(system_table, L"  Boot manager 0.2.0\r\n\r\n");
    console_write(system_table, L"  Welcome. The system firmware started VallyOS.\r\n");
    console_write(system_table, L"  This is the first themed startup screen.\r\n\r\n");
    console_write(system_table, L"  Current screen theme: ");
    console_write(system_table, (efi_char16 *)theme_names[theme_index]);
    console_write(system_table, L"\r\n\r\n");
    console_write(system_table, L"  This screen uses a theme selected by the screen itself.\r\n");
    console_write(system_table, L"  Kernel loading is not available yet.\r\n");
}

efi_status EFIAPI efi_main(
    void *image_handle,
    efi_system_table *system_table
) {
    (void)image_handle;
    show_welcome(system_table, 0);
    return 0;
}
