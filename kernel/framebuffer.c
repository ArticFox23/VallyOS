#include "framebuffer.h"

#define GOP_PIXEL_BGR 0
#define GOP_PIXEL_RGB 1

void framebuffer_put_pixel(const vally_boot_info *boot, vally_u32 x, vally_u32 y, vally_u32 color) {
    if (!boot || !boot->framebuffer.base_address) return;
    const vally_framebuffer_info *fb = &boot->framebuffer;
    if (x >= fb->width || y >= fb->height ||
        (vally_u64)y * fb->pixels_per_scanline + x >= fb->buffer_size / 4) return;
    volatile vally_u32 *pixels = (volatile vally_u32 *)(vally_u64)fb->base_address;
    if (fb->pixel_format == GOP_PIXEL_RGB)
        color = (color & 0xff00ff00) | ((color & 0x00ff0000) >> 16) | ((color & 0x000000ff) << 16);
    pixels[(vally_u64)y * fb->pixels_per_scanline + x] = color;
}

void framebuffer_fill_rect(const vally_boot_info *boot, vally_u32 x, vally_u32 y,
                           vally_u32 width, vally_u32 height, vally_u32 color) {
    if (!boot || x >= boot->framebuffer.width || y >= boot->framebuffer.height) return;
    if (width > boot->framebuffer.width - x) width = boot->framebuffer.width - x;
    if (height > boot->framebuffer.height - y) height = boot->framebuffer.height - y;
    for (vally_u32 row = 0; row < height; ++row)
        for (vally_u32 col = 0; col < width; ++col)
            framebuffer_put_pixel(boot, x + col, y + row, color);
}

void framebuffer_clear(const vally_boot_info *boot, vally_u32 color) {
    if (!boot || !boot->framebuffer.base_address) return;
    for (vally_u32 y = 0; y < boot->framebuffer.height; ++y)
        for (vally_u32 x = 0; x < boot->framebuffer.width; ++x)
            framebuffer_put_pixel(boot, x, y, color);
}

void kernel_panic(const vally_boot_info *boot) {
    if (boot && boot->framebuffer.width && boot->framebuffer.height) {
        framebuffer_clear(boot, 0x00380020);
        vally_u32 size = boot->framebuffer.width < boot->framebuffer.height
            ? boot->framebuffer.width : boot->framebuffer.height;
        vally_u32 center_x = boot->framebuffer.width / 2;
        vally_u32 center_y = boot->framebuffer.height / 2;
        for (vally_u32 i = 0; i < size / 8; ++i) {
            framebuffer_fill_rect(boot, center_x - i, center_y + i, 3, 3, 0x00ffffff);
            framebuffer_fill_rect(boot, center_x + i, center_y + i, 3, 3, 0x00ffffff);
        }
    }
    for (;;) __asm__ volatile ("hlt");
}
