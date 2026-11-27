#ifndef VALLY_FRAMEBUFFER_H
#define VALLY_FRAMEBUFFER_H
#include "boot_info.h"
void framebuffer_put_pixel(const vally_boot_info *boot, vally_u32 x, vally_u32 y, vally_u32 color);
void framebuffer_fill_rect(const vally_boot_info *boot, vally_u32 x, vally_u32 y, vally_u32 width, vally_u32 height, vally_u32 color);
void framebuffer_clear(const vally_boot_info *boot, vally_u32 color);
void kernel_panic(const vally_boot_info *boot);
#endif
