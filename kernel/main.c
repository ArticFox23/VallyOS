#include "boot_info.h"
#include "framebuffer.h"
#include "memory.h"
#include "keyboard.h"
#include "interrupts.h"

#define GOP_PIXEL_RGB 0
#define GOP_PIXEL_BGR 1

typedef struct {
    vally_u32 background;
    vally_u32 foreground;
    vally_u32 accent;
    vally_u32 mountain;
    vally_u32 sunlight;
    vally_u32 error;
} vally_graphics_theme;

static const vally_graphics_theme kernel_themes[] = {
    { 0x00141f33, 0x00f1f3f5, 0x0038add0, 0x00916c46, 0x00f9b83f, 0x00ee6677 },
    { 0x00f6f6f4, 0x00656565, 0x0038add0, 0x00916c46, 0x00f9b83f, 0x00d74747 },
    { 0x00150f05, 0x00f9b83f, 0x00d49225, 0x00916c46, 0x00ffc24b, 0x00ee6677 },
    { 0x00000000, 0x00ffffff, 0x0000ffff, 0x00ffffff, 0x00ffe04a, 0x00ff6666 }
};
static const char *kernel_theme_names[] = {
    "MIDNIGHT BLUE", "SOFT LIGHT", "WARM AMBER", "HIGH CONTRAST"
};
#define KERNEL_THEME_COUNT VALLY_THEME_COUNT

typedef char check_kernel_theme_count[(sizeof(kernel_themes) / sizeof(kernel_themes[0]) == VALLY_THEME_COUNT) ? 1 : -1];

static void draw_centered_text(const vally_boot_info *boot, vally_u32 y,
                                const char *text, vally_u32 color) {
    vally_u32 width = 0;
    while (text[width]) ++width;
    framebuffer_draw_text(boot, (boot->framebuffer.width - width * 6) / 2,
                          y, 1, text, color);
}

static vally_u32 append_page_count(char *text, vally_u64 free_pages) {
    char digits[20];
    vally_u32 count = 0;
    do {
        digits[count++] = (char)('0' + free_pages % 10);
        free_pages /= 10;
    } while (free_pages);
    for (vally_u32 i = 0; i < count; ++i)
        text[11 + i] = digits[count - 1 - i];
    text[11 + count] = '\0';
    return 11 + count;
}

static void draw_logo(const vally_boot_info *boot, const vally_graphics_theme *theme, vally_u32 theme_index, vally_u64 free_pages, vally_u32 save_status, int appearance_page, vally_u32 selected_menu) {
    const vally_framebuffer_info *fb = &boot->framebuffer;
    vally_u32 scale = (fb->width - 40) / 69;
    vally_u32 height_scale = (fb->height - 86) / 18;
    if (scale > height_scale) scale = height_scale;
    if (scale > 8) scale = 8;

    vally_u32 icon_size = 18 * scale;
    vally_u32 word_width = 47 * scale;
    vally_u32 total_width = icon_size + 4 * scale + word_width;
    vally_u32 x0 = (fb->width - total_width) / 2;
    vally_u32 total_height = icon_size + 86;
    vally_u32 y0 = (fb->height - total_height) / 2;
    int center_x = (int)(x0 + 9 * scale);
    int center_y = (int)(y0 + 9 * scale);
    vally_u32 text_x = x0 + icon_size + 6 * scale;
    vally_u32 text_y = y0 + (icon_size - 7 * scale) / 2;

    framebuffer_clear(boot, theme->background);
    framebuffer_draw_circle(boot, center_x, center_y, (int)(9 * scale), theme->accent);
    framebuffer_draw_circle(boot, center_x, center_y, (int)(9 * scale - 2), theme->accent);
    framebuffer_fill_circle(boot, center_x, center_y - (int)(2 * scale),
                            (int)(2 * scale), theme->sunlight);
    framebuffer_draw_line(boot, center_x, center_y - (int)(7 * scale),
                          center_x, center_y - (int)(5 * scale), theme->sunlight);
    framebuffer_draw_line(boot, center_x - (int)(6 * scale), center_y - (int)(6 * scale),
                          center_x - (int)(4 * scale), center_y - (int)(4 * scale), theme->sunlight);
    framebuffer_draw_line(boot, center_x + (int)(6 * scale), center_y - (int)(6 * scale),
                          center_x + (int)(4 * scale), center_y - (int)(4 * scale), theme->sunlight);

    framebuffer_draw_line(boot, center_x - (int)(7 * scale), center_y + (int)(4 * scale),
                          center_x - (int)(3 * scale), center_y - (int)(2 * scale), theme->mountain);
    framebuffer_draw_line(boot, center_x - (int)(3 * scale), center_y - (int)(2 * scale),
                          center_x + (int)(2 * scale), center_y + (int)(4 * scale), theme->mountain);
    framebuffer_draw_line(boot, center_x + (int)(2 * scale), center_y + (int)(4 * scale),
                          center_x + (int)(6 * scale), center_y - (int)(1 * scale), theme->mountain);
    framebuffer_draw_line(boot, center_x + (int)(6 * scale), center_y - (int)(1 * scale),
                          center_x + (int)(8 * scale), center_y + (int)(4 * scale), theme->mountain);

    vally_u32 bar_y = y0 + icon_size + 8;
    vally_u32 ready_y = bar_y + 11;
    vally_u32 pages_y = ready_y + 12;
    vally_u32 theme_y = pages_y + 12;
    vally_u32 hint_y = theme_y + 12;
    vally_u32 status_y = hint_y + 12;
    vally_u32 controls_y = status_y + 12;
    char page_text[32] = "FREE PAGES ";
    vally_u32 page_length = append_page_count(page_text, free_pages);

    vally_u32 theme_width = 0;
    while (kernel_theme_names[theme_index][theme_width]) ++theme_width;
    framebuffer_draw_text(boot, text_x, text_y, scale, "VALLYOS", theme->foreground);
    framebuffer_fill_rect(boot, x0, bar_y, total_width, 3, theme->accent);
    draw_centered_text(boot, ready_y,
                       appearance_page ? "APPEARANCE" : "KERNEL READY",
                       theme->foreground);
    vally_u32 page_text_width = page_length * 6;
    framebuffer_draw_text(boot, (fb->width - page_text_width) / 2, pages_y,
                          1, page_text, theme->foreground);
    framebuffer_draw_text(boot, (fb->width - theme_width * 6) / 2, theme_y,
                          1, kernel_theme_names[theme_index], theme->foreground);
    if (appearance_page) {
        draw_centered_text(boot, hint_y, "ARROWS PREVIEW ENTER SAVE", theme->foreground);
        const char *status_text = save_status == 1 ? "THEME SAVED" :
                                  save_status == 2 ? "SAVE FAILED" : "PREVIEW THEME";
        vally_u32 status_width = 0;
        while (status_text[status_width]) ++status_width;
        framebuffer_draw_text(boot, (fb->width - status_width * 6) / 2, status_y,
                              1, status_text, save_status == 2 ? theme->error : theme->foreground);
        draw_centered_text(boot, controls_y, "ESC BACK", theme->foreground);
    } else {
        draw_centered_text(boot, hint_y, "APPEARANCE",
                           selected_menu == 0 ? theme->accent : theme->foreground);
        draw_centered_text(boot, status_y, "SYSTEM INFORMATION",
                           selected_menu == 1 ? theme->accent : theme->foreground);
        draw_centered_text(boot, controls_y, "UP DOWN ENTER OPEN", theme->foreground);
    }
}

static void draw_information(const vally_boot_info *boot, const vally_graphics_theme *theme,
                             vally_u32 theme_index, vally_u64 free_pages,
                             vally_u32 tpm2_available, vally_u64 uptime_seconds) {
    const vally_framebuffer_info *fb = &boot->framebuffer;
    vally_u32 top = (fb->height - 128) / 2;
    char page_text[32] = "FREE PAGES ";
    char uptime_text[32] = "UPTIME ";
    vally_u32 page_length = append_page_count(page_text, free_pages);
    char digits[20];
    vally_u32 digit_count = 0;
    do {
        digits[digit_count++] = (char)('0' + uptime_seconds % 10);
        uptime_seconds /= 10;
    } while (uptime_seconds);
    for (vally_u32 i = 0; i < digit_count; ++i)
        uptime_text[7 + i] = digits[digit_count - 1 - i];
    uptime_text[7 + digit_count] = '\0';

    framebuffer_clear(boot, theme->background);
    framebuffer_fill_rect(boot, fb->width / 4, top + 18, fb->width / 2, 3, theme->accent);
    draw_centered_text(boot, top, "VALLYOS", theme->foreground);
    draw_centered_text(boot, top + 28, "SYSTEM INFORMATION", theme->foreground);
    draw_centered_text(boot, top + 46, "ARCH X86 64", theme->foreground);
    framebuffer_draw_text(boot, (fb->width - page_length * 6) / 2, top + 58,
                          1, page_text, theme->foreground);
    draw_centered_text(boot, top + 70,
                       tpm2_available ? "TPM2 UEFI INTERFACE" : "TPM2 NOT DETECTED",
                       theme->foreground);
    draw_centered_text(boot, top + 82, "GRAPHICS ACTIVE", theme->foreground);
    draw_centered_text(boot, top + 94, kernel_theme_names[theme_index], theme->foreground);
    draw_centered_text(boot, top + 106, uptime_text, theme->foreground);
    draw_centered_text(boot, top + 124, "ESC BACK", theme->foreground);
}

static void draw_login(const vally_boot_info *boot, const vally_graphics_theme *theme,
                       const char *password, vally_u32 password_length, vally_u32 status,
                       vally_u64 startup_ticks) {
    const vally_framebuffer_info *fb = &boot->framebuffer;
    vally_u32 top = (fb->height - 118) / 2;
    vally_u32 field_width = 260;
    vally_u32 field_x = (fb->width - field_width) / 2;
    framebuffer_clear(boot, theme->background);
    draw_centered_text(boot, top, "VALLYOS", theme->accent);
    draw_centered_text(boot, top + 18, "WELCOME", theme->foreground);
    framebuffer_fill_rect(boot, fb->width / 2 - 80, top + 31, 160, 2, theme->accent);
    draw_centered_text(boot, top + 42, "PASSWORD", theme->foreground);
    framebuffer_fill_rect(boot, field_x, top + 56, field_width, 2, theme->accent);
    framebuffer_fill_rect(boot, field_x, top + 76, field_width, 2, theme->accent);
    framebuffer_fill_rect(boot, field_x, top + 56, 2, 22, theme->accent);
    framebuffer_fill_rect(boot, field_x + field_width - 2, top + 56, 2, 22, theme->accent);
    for (vally_u32 i = 0; i < password_length; ++i)
        framebuffer_fill_circle(boot, (int)(field_x + 12 + i * 12), (int)(top + 66), 3,
                                theme->foreground);
    draw_centered_text(boot, top + 84, "TYPE PASSWORD ENTER", theme->foreground);
    draw_centered_text(boot, top + 98,
                       status == 1 ? "PASSWORD NOT VERIFIED" :
                       status == 2 ? "ENTER PASSWORD FIRST" : "AUTHENTICATION NOT CONFIGURED",
                       status ? theme->error : theme->foreground);

    char time_text[32] = "KERNEL START 0.0S";
    char digits[20];
    vally_u64 seconds = startup_ticks / VALLY_TIMER_HZ;
    vally_u32 count = 0;
    do {
        digits[count++] = (char)('0' + seconds % 10);
        seconds /= 10;
    } while (seconds);
    vally_u32 pos = 13;
    for (vally_u32 i = 0; i < count; ++i) time_text[pos++] = digits[count - 1 - i];
    time_text[pos++] = '.';
    time_text[pos++] = (char)('0' + (startup_ticks % VALLY_TIMER_HZ) * 10 / VALLY_TIMER_HZ);
    time_text[pos++] = 'S';
    time_text[pos] = '\0';
    draw_centered_text(boot, top + 110, time_text, theme->foreground);
}

static int check_page_allocator(void) {
    vally_u64 block = memory_alloc_pages(2);
    if (!block || !memory_free_pages(block, 2)) return 0;
    vally_u64 first = memory_alloc_page();
    vally_u64 second = memory_alloc_page();
    return first == block + 4096 && second == block;
}

void kernel_main(const vally_boot_info *boot_info) {
    if (!boot_info || boot_info->magic != VALLY_BOOT_INFO_MAGIC ||
        boot_info->version != VALLY_BOOT_INFO_VERSION ||
        boot_info->structure_size < sizeof(vally_boot_info) ||
        boot_info->theme_index >= KERNEL_THEME_COUNT ||
        (boot_info->framebuffer.pixel_format != GOP_PIXEL_BGR &&
         boot_info->framebuffer.pixel_format != GOP_PIXEL_RGB) ||
        boot_info->framebuffer.pixels_per_scanline < boot_info->framebuffer.width ||
        !boot_info->framebuffer.base_address ||
        boot_info->framebuffer.width < 430 || boot_info->framebuffer.height < 140) {
        for (;;) __asm__ volatile ("hlt");
    }

    interrupts_init(boot_info);
    vally_u64 kernel_start_ticks = timer_ticks();
    int memory_ready = memory_init(boot_info) && check_page_allocator();
    if (!memory_ready) kernel_panic(boot_info);

    vally_u32 theme_index = boot_info->theme_index;
    vally_u32 saved_theme_index = theme_index;
    vally_u32 save_status = 0;
    vally_u32 page = 3;
    char password[20] = { 0 };
    vally_u32 password_length = 0;
    vally_u32 login_status = 0;
    vally_u32 selected_menu = 0;
    vally_u64 free_pages = memory_available_pages();
    vally_u64 info_second = ~0ULL;
    draw_login(boot_info, &kernel_themes[theme_index], password, password_length, login_status, 0);
    vally_u64 first_screen_ticks = timer_ticks() - kernel_start_ticks;
    draw_login(boot_info, &kernel_themes[theme_index], password, password_length, login_status, first_screen_ticks);
    for (;;) {
        char character = 0;
        vally_key key = keyboard_poll(&character);
        if (page == 2) {
            vally_u64 seconds = timer_ticks() / VALLY_TIMER_HZ;
            if (seconds != info_second) {
                info_second = seconds;
                draw_information(boot_info, &kernel_themes[theme_index], theme_index, free_pages,
                                 boot_info->tpm2_interface_available, seconds);
            }
        }
        if (page == 3) {
            if (character && password_length < sizeof(password) - 1) {
                password[password_length++] = character;
                password[password_length] = '\0';
                login_status = 0;
            } else if (key == VALLY_KEY_BACKSPACE && password_length) {
                password[--password_length] = '\0';
                login_status = 0;
            } else if (key == VALLY_KEY_ENTER) {
                login_status = password_length ? 1 : 2;
                for (vally_u32 i = 0; i < sizeof(password); ++i) password[i] = 0;
                password_length = 0;
            }
            if (character || key == VALLY_KEY_BACKSPACE || key == VALLY_KEY_ENTER)
                draw_login(boot_info, &kernel_themes[theme_index], password, password_length,
                           login_status, first_screen_ticks);
            else
                __asm__ volatile ("hlt");
            continue;
        }
        if (page == 0) {
            if (key == VALLY_KEY_UP || key == VALLY_KEY_DOWN)
                selected_menu = 1 - selected_menu;
            else if (key == VALLY_KEY_ENTER) {
                page = selected_menu + 1;
                save_status = 0;
            } else {
                __asm__ volatile ("hlt");
                continue;
            }
        } else if (page == 1) {
            if (key == VALLY_KEY_LEFT || key == VALLY_KEY_UP) {
                theme_index = (theme_index + KERNEL_THEME_COUNT - 1) % KERNEL_THEME_COUNT;
                save_status = 0;
            } else if (key == VALLY_KEY_RIGHT || key == VALLY_KEY_DOWN) {
                theme_index = (theme_index + 1) % KERNEL_THEME_COUNT;
                save_status = 0;
            } else if (key == VALLY_KEY_ENTER) {
                save_status = efi_save_theme(theme_index) ? 1 : 2;
                if (save_status == 1) saved_theme_index = theme_index;
            } else if (key == VALLY_KEY_ESCAPE) {
                theme_index = saved_theme_index;
                save_status = 0;
                page = 0;
            } else {
                __asm__ volatile ("hlt");
                continue;
            }
        } else if (key == VALLY_KEY_ESCAPE) {
            page = 0;
        } else {
            __asm__ volatile ("hlt");
            continue;
        }

        if (page == 2) {
            info_second = timer_ticks() / VALLY_TIMER_HZ;
            draw_information(boot_info, &kernel_themes[theme_index], theme_index, free_pages,
                             boot_info->tpm2_interface_available, info_second);
        } else
            draw_logo(boot_info, &kernel_themes[theme_index], theme_index, free_pages,
                      save_status, page == 1, selected_menu);
    }
}
