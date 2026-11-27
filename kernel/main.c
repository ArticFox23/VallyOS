#include "boot_info.h"
#include "framebuffer.h"
#include "memory.h"

#define GOP_PIXEL_BGR 0
#define GOP_PIXEL_RGB 1

typedef struct {
    vally_u32 background;
    vally_u32 foreground;
    vally_u32 accent;
    vally_u32 mountain;
    vally_u32 sunlight;
    vally_u32 error;
} vally_graphics_theme;

static const vally_graphics_theme kernel_theme = {
    .background = 0x00f6f6f4,
    .foreground = 0x00656565,
    .accent = 0x0038add0,
    .mountain = 0x00916c46,
    .sunlight = 0x00f9b83f,
    .error = 0x00d74747
};

static void draw_logo(const vally_boot_info *boot, const vally_graphics_theme *theme, int memory_ready, vally_u64 free_pages) {
    const vally_framebuffer_info *fb = &boot->framebuffer;
    vally_u32 scale = (fb->width - 40) / 69;
    vally_u32 height_scale = (fb->height - 40) / 18;
    if (scale > height_scale) scale = height_scale;
    if (scale > 8) scale = 8;

    vally_u32 icon_size = 18 * scale;
    vally_u32 word_width = 47 * scale;
    vally_u32 total_width = icon_size + 4 * scale + word_width;
    vally_u32 x0 = (fb->width - total_width) / 2;
    vally_u32 total_height = icon_size + 38;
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

    framebuffer_draw_text(boot, text_x, text_y, scale, "VALLYOS", theme->foreground);
    framebuffer_fill_rect(boot, x0, bar_y, total_width, 3,
                          memory_ready ? theme->accent : theme->error);
    framebuffer_draw_text(boot, (fb->width - 72) / 2, ready_y,
                          1, "KERNEL READY", theme->foreground);
    vally_u32 page_text_width = (11 + digit_count) * 6;
    framebuffer_draw_text(boot, (fb->width - page_text_width) / 2, pages_y,
                          1, page_text, theme->foreground);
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
        (boot_info->framebuffer.pixel_format != GOP_PIXEL_BGR &&
         boot_info->framebuffer.pixel_format != GOP_PIXEL_RGB) ||
        boot_info->framebuffer.pixels_per_scanline < boot_info->framebuffer.width ||
        !boot_info->framebuffer.base_address ||
        boot_info->framebuffer.width < 430 || boot_info->framebuffer.height < 140) {
        for (;;) __asm__ volatile ("hlt");
    }

    int memory_ready = memory_init(boot_info) && check_page_allocator();
    if (!memory_ready) kernel_panic(boot_info);
    draw_logo(boot_info, &kernel_theme, memory_ready, memory_available_pages());
    for (;;) __asm__ volatile ("hlt");
}
