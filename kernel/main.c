#include "boot_info.h"
#include "framebuffer.h"
#include "memory.h"

#define GOP_PIXEL_BGR 0
#define GOP_PIXEL_RGB 1

typedef struct {
    vally_u32 background;
    vally_u32 foreground;
    vally_u32 accent;
    vally_u32 error;
} vally_graphics_theme;

static const vally_graphics_theme kernel_theme = {
    .background = 0x00102038,
    .foreground = 0x00f4f7fb,
    .accent = 0x0030c8d8,
    .error = 0x00e05050
};

static void draw_logo(const vally_boot_info *boot, const vally_graphics_theme *theme, int memory_ready) {
    static const vally_u8 glyphs[6][7] = {
        {17,17,17,17,10,10,4}, {14,17,17,31,17,17,17},
        {16,16,16,16,16,16,31}, {17,17,17,10,10,4,4},
        {14,17,17,17,17,17,14}, {15,16,16,14,1,1,30}
    };
    static const vally_u8 word[7] = {0,1,2,2,3,4,5};
    const vally_framebuffer_info *fb = &boot->framebuffer;
    vally_u32 scale = 8, glyph_width = 5 * scale, gap = 2 * scale;
    vally_u32 total_width = 7 * glyph_width + 6 * gap;
    vally_u32 x0 = (fb->width - total_width) / 2;
    vally_u32 y0 = fb->height / 2 - (7 * scale) / 2;

    framebuffer_clear(boot, theme->background);
    framebuffer_fill_rect(boot, x0 - 24, y0 + 7 * scale + 20,
                          total_width + 48, 4,
                          memory_ready ? theme->accent : theme->error);

    for (vally_u32 i = 0; i < 7; ++i) {
        const vally_u8 *glyph = glyphs[word[i]];
        for (vally_u32 row = 0; row < 7; ++row)
            for (vally_u32 col = 0; col < 5; ++col)
                if (glyph[row] & (1u << (4 - col)))
                    framebuffer_fill_rect(boot, x0 + i * (glyph_width + gap) + col * scale,
                                          y0 + row * scale, scale - 1, scale - 1,
                                          theme->foreground);
    }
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
