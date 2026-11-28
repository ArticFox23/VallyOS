#include "boot_info.h"
#include "framebuffer.h"
#include "memory.h"
#include "keyboard.h"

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
    { 0x00150f05, 0x00f9b83f, 0x00d49225, 0x00916c46, 0x00ffc24b, 0x00ee6677 }
};
static const char *kernel_theme_names[] = {
    "MIDNIGHT BLUE", "SOFT LIGHT", "WARM AMBER"
};
static vally_efi_guid theme_guid = {
    0x73564c56, 0x4f53, 0x4f53, {0x91,0x2a,0x56,0x41,0x4c,0x4c,0x59,0x01}
};
static vally_u16 theme_variable_name[] = L"VallyOSTheme";
#define KERNEL_THEME_COUNT VALLY_THEME_COUNT

typedef char check_kernel_theme_count[(sizeof(kernel_themes) / sizeof(kernel_themes[0]) == VALLY_THEME_COUNT) ? 1 : -1];

#define EFI_VARIABLE_FLAGS 7

static void draw_logo(const vally_boot_info *boot, const vally_graphics_theme *theme, vally_u32 theme_index, vally_u64 free_pages, vally_u32 save_status) {
    const vally_framebuffer_info *fb = &boot->framebuffer;
    vally_u32 scale = (fb->width - 40) / 69;
    vally_u32 height_scale = (fb->height - 74) / 18;
    if (scale > height_scale) scale = height_scale;
    if (scale > 8) scale = 8;

    vally_u32 icon_size = 18 * scale;
    vally_u32 word_width = 47 * scale;
    vally_u32 total_width = icon_size + 4 * scale + word_width;
    vally_u32 x0 = (fb->width - total_width) / 2;
    vally_u32 total_height = icon_size + 74;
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
    char page_text[32] = "FREE PAGES ";
    char digits[20];
    vally_u32 digit_count = 0;
    do {
        digits[digit_count++] = (char)('0' + free_pages % 10);
        free_pages /= 10;
    } while (free_pages);
    for (vally_u32 i = 0; i < digit_count; ++i)
        page_text[11 + i] = digits[digit_count - 1 - i];
    page_text[11 + digit_count] = '\0';

    vally_u32 theme_width = 0;
    while (kernel_theme_names[theme_index][theme_width]) ++theme_width;
    framebuffer_draw_text(boot, text_x, text_y, scale, "VALLYOS", theme->foreground);
    framebuffer_fill_rect(boot, x0, bar_y, total_width, 3, theme->accent);
    framebuffer_draw_text(boot, (fb->width - 72) / 2, ready_y,
                          1, "KERNEL READY", theme->foreground);
    vally_u32 page_text_width = (11 + digit_count) * 6;
    framebuffer_draw_text(boot, (fb->width - page_text_width) / 2, pages_y,
                          1, page_text, theme->foreground);
    framebuffer_draw_text(boot, (fb->width - theme_width * 6) / 2, theme_y,
                          1, kernel_theme_names[theme_index], theme->foreground);
    framebuffer_draw_text(boot, (fb->width - 150) / 2, hint_y,
                          1, "ARROWS PREVIEW ENTER SAVE", theme->foreground);
    const char *status_text = save_status == 1 ? "THEME SAVED" :
                              save_status == 2 ? "SAVE FAILED" : "ENTER SAVES THEME";
    vally_u32 status_width = 0;
    while (status_text[status_width]) ++status_width;
    framebuffer_draw_text(boot, (fb->width - status_width * 6) / 2, status_y,
                          1, status_text, save_status == 2 ? theme->error : theme->foreground);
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

    int memory_ready = memory_init(boot_info) && check_page_allocator();
    if (!memory_ready) kernel_panic(boot_info);

    vally_u32 theme_index = boot_info->theme_index;
    vally_u32 saved_theme_index = theme_index;
    vally_u32 save_status = 0;
    vally_u64 free_pages = memory_available_pages();
    draw_logo(boot_info, &kernel_themes[theme_index], theme_index, free_pages, save_status);
    for (;;) {
        vally_key key = keyboard_poll();
        if (key == VALLY_KEY_LEFT || key == VALLY_KEY_UP) {
            theme_index = (theme_index + KERNEL_THEME_COUNT - 1) % KERNEL_THEME_COUNT;
            save_status = 0;
        } else if (key == VALLY_KEY_RIGHT || key == VALLY_KEY_DOWN) {
            theme_index = (theme_index + 1) % KERNEL_THEME_COUNT;
            save_status = 0;
        } else if (key == VALLY_KEY_ENTER) {
            vally_u8 selected_theme = (vally_u8)theme_index;
            save_status = boot_info->set_variable &&
                boot_info->set_variable(theme_variable_name, &theme_guid, EFI_VARIABLE_FLAGS,
                                        sizeof(selected_theme), &selected_theme) == 0 ? 1 : 2;
            if (save_status == 1) saved_theme_index = theme_index;
        } else if (key == VALLY_KEY_ESCAPE) {
            theme_index = saved_theme_index;
            save_status = 0;
        } else {
            __asm__ volatile ("pause");
            continue;
        }
        draw_logo(boot_info, &kernel_themes[theme_index], theme_index, free_pages, save_status);
    }
}
