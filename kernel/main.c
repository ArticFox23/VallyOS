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

static void draw_logo(const vally_boot_info *boot, const vally_graphics_theme *theme, int memory_ready) {
    static const vally_u8 glyphs[6][7] = {
        {17,17,17,17,10,10,4}, {14,17,17,31,17,17,17},
        {16,16,16,16,16,16,31}, {17,17,17,10,10,4,4},
        {14,17,17,17,17,17,14}, {15,16,16,14,1,1,30}
    };
    static const vally_u8 word[7] = {0,1,2,2,3,4,5};
    const vally_framebuffer_info *fb = &boot->framebuffer;
    vally_u32 scale = (fb->width - 40) / 69;
    vally_u32 height_scale = (fb->height - 24) / 18;
    if (scale > height_scale) scale = height_scale;
    if (scale > 8) scale = 8;

    vally_u32 icon_size = 18 * scale;
    vally_u32 glyph_width = 5 * scale, gap = 2 * scale;
    vally_u32 word_width = 7 * glyph_width + 6 * gap;
    vally_u32 total_width = icon_size + 4 * scale + word_width;
    vally_u32 x0 = (fb->width - total_width) / 2;
    vally_u32 y0 = (fb->height - icon_size) / 2;
    int center_x = (int)(x0 + 9 * scale);
    int center_y = (int)(y0 + 9 * scale);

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

    vally_u32 text_x = x0 + icon_size + 4 * scale;
    vally_u32 text_y = y0 + (icon_size - 7 * scale) / 2;
    for (vally_u32 i = 0; i < 7; ++i) {
        const vally_u8 *glyph = glyphs[word[i]];
        for (vally_u32 row = 0; row < 7; ++row)
            for (vally_u32 col = 0; col < 5; ++col)
                if (glyph[row] & (1u << (4 - col)))
                    framebuffer_fill_rect(boot,
                        text_x + i * (glyph_width + gap) + col * scale,
                        text_y + row * scale, scale - 1, scale - 1, theme->foreground);
    }

    framebuffer_fill_rect(boot, x0, y0 + icon_size + 8,
                          total_width, 3, memory_ready ? theme->accent : theme->error);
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
    draw_logo(boot_info, &kernel_theme, memory_ready);
    for (;;) __asm__ volatile ("hlt");
}
