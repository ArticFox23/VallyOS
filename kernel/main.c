#include "boot_info.h"
#include "memory.h"

#define GOP_PIXEL_BGR 0
#define GOP_PIXEL_RGB 1

static void halt_cpu(void) {
    for (;;) __asm__ volatile ("hlt");
}

static void put_pixel(const vally_boot_info *boot, vally_u32 x, vally_u32 y, vally_u32 color) {
    const vally_framebuffer_info *fb = &boot->framebuffer;
    if (x >= fb->width || y >= fb->height ||
        (vally_u64)y * fb->pixels_per_scanline + x >= fb->buffer_size / 4) return;
    volatile vally_u32 *pixels = (volatile vally_u32 *)(vally_u64)fb->base_address;
    if (fb->pixel_format == GOP_PIXEL_RGB)
        color = (color & 0xff00ff00) | ((color & 0x00ff0000) >> 16) | ((color & 0x000000ff) << 16);
    pixels[(vally_u64)y * fb->pixels_per_scanline + x] = color;
}

static void fill_rect(const vally_boot_info *boot, vally_u32 x, vally_u32 y,
                      vally_u32 width, vally_u32 height, vally_u32 color) {
    for (vally_u32 row = 0; row < height; ++row)
        for (vally_u32 col = 0; col < width; ++col)
            put_pixel(boot, x + col, y + row, color);
}

static void draw_logo(const vally_boot_info *boot, int memory_ready) {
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

    for (vally_u32 y = 0; y < fb->height; ++y)
        for (vally_u32 x = 0; x < fb->width; ++x)
            put_pixel(boot, x, y, 0x00102038);
    fill_rect(boot, x0 - 24, y0 + 7 * scale + 20, total_width + 48, 4, memory_ready ? 0x0030c8d8 : 0x00e05050);

    for (vally_u32 i = 0; i < 7; ++i) {
        const vally_u8 *glyph = glyphs[word[i]];
        for (vally_u32 row = 0; row < 7; ++row)
            for (vally_u32 col = 0; col < 5; ++col)
                if (glyph[row] & (1u << (4 - col)))
                    fill_rect(boot, x0 + i * (glyph_width + gap) + col * scale,
                              y0 + row * scale, scale - 1, scale - 1, 0x00f4f7fb);
    }
}

static int check_page_allocator(void) {
    vally_u64 block = memory_alloc_pages(2);
    if (!block || !memory_free_page(block) || !memory_free_page(block + 4096)) return 0;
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
        boot_info->framebuffer.width < 420 || boot_info->framebuffer.height < 100) halt_cpu();

    int memory_ready = memory_init(boot_info) && check_page_allocator();
    draw_logo(boot_info, memory_ready);
    halt_cpu();
}
