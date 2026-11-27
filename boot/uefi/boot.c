#include "console.h"

#define EFI_SCAN_UP 1
#define EFI_SCAN_DOWN 2
#define EFI_SCAN_ESC 23
#define EFI_KEY_ENTER 13
#define EFI_NOT_READY 0x8000000000000006ULL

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

#define THEME_COUNT (sizeof(screen_themes) / sizeof(screen_themes[0]))

static void show_welcome(efi_system_table *system_table, u32 theme_index) {
    console_apply_theme(system_table, &screen_themes[theme_index]);
    console_clear(system_table);
    console_write(system_table, L"\r\n  V A L L Y O S\r\n");
    console_write(system_table, L"  Boot manager 0.3.0\r\n\r\n");
    console_write(system_table, L"  Welcome. The system firmware started VallyOS.\r\n");
    console_write(system_table, L"  This screen owns its theme.\r\n\r\n");
    console_write(system_table, L"  Theme: ");
    console_write(system_table, (efi_char16 *)theme_names[theme_index]);
    console_write(system_table, L"\r\n\r\n");
    console_write(system_table, L"  Up/Down: change theme   Enter: confirm   Esc: exit\r\n\r\n");
    console_write(system_table, L"  Kernel loading is not available yet.\r\n");
}

efi_status EFIAPI efi_main(void *image_handle, efi_system_table *system_table) {
    (void)image_handle;
    u32 selected_theme = 0;
    efi_input_key key;

    show_welcome(system_table, selected_theme);
    for (;;) {
        efi_status status = console_read_key(system_table, &key);
        if (status == EFI_NOT_READY) {
            continue;
        }
        if (status != 0) {
            return status;
        }

        if (key.scan_code == EFI_SCAN_UP || key.scan_code == EFI_SCAN_DOWN) {
            if (key.scan_code == EFI_SCAN_UP) {
                selected_theme = (selected_theme + THEME_COUNT - 1) % THEME_COUNT;
            } else {
                selected_theme = (selected_theme + 1) % THEME_COUNT;
            }
            show_welcome(system_table, selected_theme);
        } else if (key.unicode_char == EFI_KEY_ENTER || key.scan_code == EFI_SCAN_ESC) {
            return 0;
        }
    }
}
