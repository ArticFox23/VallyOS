#include "console.h"
#include "loader.h"

#define EFI_SCAN_UP 1
#define EFI_SCAN_DOWN 2
#define EFI_SCAN_ESC 23
#define EFI_KEY_ENTER 13
#define EFI_NOT_READY 0x8000000000000006ULL

typedef enum { MENU_BOOT, MENU_THEME, MENU_INFO, MENU_COUNT } menu_item;
static const vally_theme screen_themes[] = {
    { .foreground = 0x0f, .background = 0x01 },
    { .foreground = 0x00, .background = 0x07 },
    { .foreground = 0x0e, .background = 0x00 },
    { .foreground = 0x0f, .background = 0x00 }
};
static const efi_char16 *theme_names[] = {
    L"Midnight blue", L"Soft light", L"Warm amber", L"High contrast"
};
#define THEME_COUNT (sizeof(screen_themes) / sizeof(screen_themes[0]))

static void draw_menu(efi_system_table *st, u32 theme, u32 selected) {
    console_apply_theme(st, &screen_themes[theme]);
    console_clear(st);
    console_write(st, L"\r\n  V A L L Y O S\r\n  Boot manager 0.7.0\r\n\r\n");
    console_write(st, selected == MENU_BOOT ? L"  > Start VallyOS\r\n" : L"    Start VallyOS\r\n");
    console_write(st, selected == MENU_THEME ? L"  > Appearance\r\n" : L"    Appearance\r\n");
    console_write(st, selected == MENU_INFO ? L"  > System information\r\n" : L"    System information\r\n");
    console_write(st, L"\r\n  Theme: ");
    console_write(st, (efi_char16 *)theme_names[theme]);
    console_write(st, L"\r\n  Up/Down: select   Enter: open   Esc: exit\r\n");
}

static void draw_appearance(efi_system_table *st, u32 preview, u32 active) {
    console_apply_theme(st, &screen_themes[preview]);
    console_clear(st);
    console_write(st, L"\r\n  V A L L Y O S / APPEARANCE\r\n\r\n");
    for (u32 i = 0; i < THEME_COUNT; ++i) {
        console_write(st, preview == i ? L"  > " : L"    ");
        console_write(st, (efi_char16 *)theme_names[i]);
        if (active == i) console_write(st, L"  (saved)");
        console_write(st, L"\r\n");
    }
    console_write(st, L"\r\n  Up/Down: preview   Enter: save   Esc: cancel\r\n");
}

static void wait_for_key(efi_system_table *st) {
    efi_input_key key;
    for (;;) {
        efi_status status = console_read_key(st, &key);
        if (status != EFI_NOT_READY) return;
        if (console_wait_for_key(st) != 0) return;
    }
}

static void show_message(efi_system_table *st, u32 theme, efi_char16 *title, efi_char16 *message) {
    console_apply_theme(st, &screen_themes[theme]);
    console_clear(st);
    console_write(st, L"\r\n  V A L L Y O S\r\n\r\n  ");
    console_write(st, title);
    console_write(st, L"\r\n\r\n  ");
    console_write(st, message);
    console_write(st, L"\r\n\r\n  Press any key to return to the menu.");
    wait_for_key(st);
}

static efi_status appearance_screen(efi_system_table *st, u32 *theme) {
    u32 active = *theme, preview = *theme;
    efi_input_key key;
    draw_appearance(st, preview, active);
    for (;;) {
        efi_status status = console_read_key(st, &key);
        if (status == EFI_NOT_READY) {
            status = console_wait_for_key(st);
            if (status != 0) return status;
            continue;
        }
        if (status != 0) return status;
        if (key.scan_code == EFI_SCAN_UP) preview = (preview + THEME_COUNT - 1) % THEME_COUNT;
        else if (key.scan_code == EFI_SCAN_DOWN) preview = (preview + 1) % THEME_COUNT;
        else if (key.scan_code == EFI_SCAN_ESC) return 0;
        else if (key.unicode_char == EFI_KEY_ENTER) {
            *theme = preview;
            status = theme_save(st, (u8)preview);
            if (status != 0) show_message(st, preview, L"Theme changed for this session", L"The firmware could not save the theme. It may reset after reboot.");
            return 0;
        }
        draw_appearance(st, preview, active);
    }
}

static void start_kernel(efi_system_table *st, void *image_handle) {
    efi_status status = boot_start_kernel(image_handle, st);
    if (status != 0)
        show_message(st, 0, L"Kernel could not start", L"Check that EFI/VALLYOS/KERNEL.EFI exists and is a valid UEFI application.");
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
        if (status == EFI_NOT_READY) {
            status = console_wait_for_key(system_table);
            if (status != 0) return status;
            continue;
        }
        if (status != 0) return status;
        if (key.scan_code == EFI_SCAN_UP) selected = (selected + MENU_COUNT - 1) % MENU_COUNT;
        else if (key.scan_code == EFI_SCAN_DOWN) selected = (selected + 1) % MENU_COUNT;
        else if (key.scan_code == EFI_SCAN_ESC) return 0;
        else if (key.unicode_char == EFI_KEY_ENTER) {
            if (selected == MENU_BOOT) start_kernel(system_table, image_handle);
            else if (selected == MENU_THEME) {
                status = appearance_screen(system_table, &theme);
                if (status != 0) return status;
            } else show_message(system_table, theme, L"System information", L"Architecture: x86-64 UEFI. Kernel: separate EFI image.");
        }
        draw_menu(system_table, theme, selected);
    }
}
