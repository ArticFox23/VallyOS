#include "console.h"

#define EFI_SCAN_UP 1
#define EFI_SCAN_DOWN 2
#define EFI_SCAN_RIGHT 3
#define EFI_SCAN_LEFT 4
#define EFI_SCAN_ESC 23
#define EFI_KEY_ENTER 13
#define EFI_NOT_READY 0x8000000000000006ULL

typedef enum { MENU_BOOT, MENU_THEME, MENU_INFO, MENU_COUNT } menu_item;
static const vally_theme screen_themes[] = {
    { .foreground = 0x0f, .background = 0x01 },
    { .foreground = 0x00, .background = 0x07 },
    { .foreground = 0x0e, .background = 0x00 }
};
static const efi_char16 *theme_names[] = { L"Midnight blue", L"Soft light", L"Warm amber" };
#define THEME_COUNT (sizeof(screen_themes) / sizeof(screen_themes[0]))

static void write_menu_item(efi_system_table *st, u32 selected, u32 item, efi_char16 *label) {
    console_write(st, selected == item ? L"  > " : L"    ");
    console_write(st, label);
    console_write(st, L"\r\n");
}

static void draw_menu(efi_system_table *st, u32 theme, u32 selected) {
    console_apply_theme(st, &screen_themes[theme]);
    console_clear(st);
    console_write(st, L"\r\n  V A L L Y O S\r\n  Boot manager 0.5.0\r\n\r\n");
    write_menu_item(st, selected, MENU_BOOT, L"Start VallyOS");
    write_menu_item(st, selected, MENU_THEME, L"Appearance");
    write_menu_item(st, selected, MENU_INFO, L"System information");
    console_write(st, L"\r\n  Theme: ");
    console_write(st, (efi_char16 *)theme_names[theme]);
    console_write(st, L"\r\n  Up/Down: menu   Left/Right: theme   Enter: select   Esc: exit\r\n");
}

static void show_message(efi_system_table *st, u32 theme, efi_char16 *title, efi_char16 *message) {
    console_apply_theme(st, &screen_themes[theme]);
    console_clear(st);
    console_write(st, L"\r\n  V A L L Y O S\r\n\r\n  ");
    console_write(st, title);
    console_write(st, L"\r\n\r\n  ");
    console_write(st, message);
    console_write(st, L"\r\n\r\n  Press any key to return to the menu.");
}

static void wait_for_key(efi_system_table *st) {
    efi_input_key key;
    while (console_read_key(st, &key) == EFI_NOT_READY) { }
}

efi_status EFIAPI efi_main(void *image_handle, efi_system_table *system_table) {
    (void)image_handle;
    u32 theme = 0, selected = MENU_BOOT;
    u8 saved_theme = 0;
    efi_input_key key;
    if (theme_load(system_table, &saved_theme) == 0 && saved_theme < THEME_COUNT) theme = saved_theme;
    draw_menu(system_table, theme, selected);
    for (;;) {
        efi_status status = console_read_key(system_table, &key);
        if (status == EFI_NOT_READY) continue;
        if (status != 0) return status;
        if (key.scan_code == EFI_SCAN_UP) selected = (selected + MENU_COUNT - 1) % MENU_COUNT;
        else if (key.scan_code == EFI_SCAN_DOWN) selected = (selected + 1) % MENU_COUNT;
        else if (key.scan_code == EFI_SCAN_LEFT) {
            theme = (theme + THEME_COUNT - 1) % THEME_COUNT;
            theme_save(system_table, (u8)theme);
        } else if (key.scan_code == EFI_SCAN_RIGHT) {
            theme = (theme + 1) % THEME_COUNT;
            theme_save(system_table, (u8)theme);
        } else if (key.scan_code == EFI_SCAN_ESC) return 0;
        else if (key.unicode_char == EFI_KEY_ENTER) {
            if (selected == MENU_BOOT) show_message(system_table, theme, L"VallyOS is not ready", L"The kernel has not been implemented yet.");
            else if (selected == MENU_THEME) show_message(system_table, theme, L"Appearance", L"Use Left and Right to preview and save the screen theme.");
            else show_message(system_table, theme, L"System information", L"Architecture: x86-64 UEFI. Kernel: not loaded.");
            wait_for_key(system_table);
        }
        draw_menu(system_table, theme, selected);
    }
}
