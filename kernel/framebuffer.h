#ifndef VALLY_FRAMEBUFFER_H
#define VALLY_FRAMEBUFFER_H
#include "boot_info.h"
void framebuffer_begin_frame(const vally_boot_info *boot);
void framebuffer_end_frame(const vally_boot_info *boot);
vally_u32 framebuffer_get_pixel(const vally_boot_info *boot,vally_u32 x,vally_u32 y);
void framebuffer_put_pixel(const vally_boot_info *boot, vally_u32 x, vally_u32 y, vally_u32 color);
void framebuffer_fill_rect(const vally_boot_info *boot, vally_u32 x, vally_u32 y, vally_u32 width, vally_u32 height, vally_u32 color);
void framebuffer_draw_text(const vally_boot_info *boot, vally_u32 x, vally_u32 y, vally_u32 scale, const char *text, vally_u32 color);
void framebuffer_draw_text_aa(const vally_boot_info *boot, vally_u32 x, vally_u32 y, vally_u32 scale, const char *text, vally_u32 color);
void framebuffer_draw_line(const vally_boot_info *boot, int x0, int y0, int x1, int y1, vally_u32 color);
void framebuffer_draw_circle(const vally_boot_info *boot, int center_x, int center_y, int radius, vally_u32 color);
void framebuffer_fill_circle(const vally_boot_info *boot, int center_x, int center_y, int radius, vally_u32 color);
void framebuffer_clear(const vally_boot_info *boot, vally_u32 color);
void kernel_panic(const vally_boot_info *boot);
#endif