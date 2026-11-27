#include "console.h"
#include "gop.h"
#include "../../kernel/boot_info.h"

#define EFI_SCAN_UP 1
#define EFI_SCAN_DOWN 2
#define EFI_SCAN_ESC 23
#define EFI_KEY_ENTER 13
#define EFI_NOT_READY 0x8000000000000006ULL
#define GOP_PIXEL_BGR 0
#define GOP_PIXEL_RGB 1
#define EFI_BUFFER_TOO_SMALL 0x8000000000000005ULL
#define EFI_MEMORY_TYPE_LOADER_DATA 2

typedef enum { MENU_BOOT, MENU_THEME, MENU_INFO, MENU_COUNT } menu_item;
static const vally_theme screen_themes[] = {
    { .foreground = 0x0f, .background = 0x01 },
    { .foreground = 0x00, .background = 0x07 },
    { .foreground = 0x0e, .background = 0x00 }
};
static const efi_char16 *theme_names[] = { L"Midnight blue", L"Soft light", L"Warm amber" };
#define THEME_COUNT (sizeof(screen_themes) / sizeof(screen_themes[0]))

static void draw_menu(efi_system_table *st, u32 theme, u32 selected) {
    console_apply_theme(st, &screen_themes[theme]);
    console_clear(st);
    console_write(st, L"\r\n  V A L L Y O S\r\n  Boot manager 0.6.0\r\n\r\n");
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

static efi_status exit_boot_services(efi_system_table *st, void *image_handle, vally_boot_info *boot_info) {
    if (!st->boot_services || !st->boot_services->get_memory_map ||
        !st->boot_services->allocate_pool || !st->boot_services->exit_boot_services) return 1;

    usize map_size = 0, map_key = 0, descriptor_size = 0;
    u32 descriptor_version = 0;
    efi_status status = st->boot_services->get_memory_map(
        &map_size, 0, &map_key, &descriptor_size, &descriptor_version);
    if (status != EFI_BUFFER_TOO_SMALL || descriptor_size == 0) return status;

    map_size += descriptor_size * 2;
    void *map = 0;
    status = st->boot_services->allocate_pool(EFI_MEMORY_TYPE_LOADER_DATA, map_size, &map);
    if (status != 0 || !map) return status ? status : 1;

    for (u32 attempt = 0; attempt < 3; ++attempt) {
        usize actual_size = map_size;
        status = st->boot_services->get_memory_map(
            &actual_size, map, &map_key, &descriptor_size, &descriptor_version);
        if (status != 0) return status;
        boot_info->memory_map.buffer = (vally_u64)map;
        boot_info->memory_map.size = actual_size;
        boot_info->memory_map.descriptor_size = descriptor_size;
        boot_info->memory_map.descriptor_version = descriptor_version;
        status = st->boot_services->exit_boot_services(image_handle, map_key);
        if (status == 0) return 0;
    }
    for (;;) __asm__ volatile ("hlt");
}

static void start_kernel(efi_system_table *st, void *image_handle) {
    efi_graphics_output_protocol *gop = 0;
    if (efi_locate_gop(st, &gop) != 0 || !gop || !gop->mode || !gop->mode->info) {
        show_message(st, 0, L"Graphics unavailable", L"VallyOS needs a UEFI graphics mode to start the kernel.");
        return;
    }
    if (gop->mode->info->pixel_format != GOP_PIXEL_BGR &&
        gop->mode->info->pixel_format != GOP_PIXEL_RGB) {
        show_message(st, 0, L"Unsupported pixel format", L"This kernel preview supports standard RGB and BGR framebuffer modes.");
        return;
    }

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
    efi_status status = exit_boot_services(st, image_handle, &boot_info);
    if (status != 0) {
        show_message(st, 0, L"Could not start kernel", L"The UEFI memory map handoff failed.");
        return;
    }
    kernel_main(&boot_info);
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
            } else show_message(system_table, theme, L"System information", L"Architecture: x86-64 UEFI. Kernel preview: linked into boot manager.");
        }
        draw_menu(system_table, theme, selected);
    }
}
