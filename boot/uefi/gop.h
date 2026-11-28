#ifndef VALLY_GOP_H
#define VALLY_GOP_H

#include "console.h"

typedef struct {
    u32 version;
    u32 horizontal_resolution;
    u32 vertical_resolution;
    u32 pixel_format;
    u32 pixel_information[4];
    u32 pixels_per_scanline;
} efi_gop_mode_info;

typedef struct {
    u32 max_mode;
    u32 mode;
    efi_gop_mode_info *info;
    usize size_of_info;
    u64 framebuffer_base;
    usize framebuffer_size;
} efi_gop_mode;

typedef struct {
    void *query_mode;
    void *set_mode;
    void *blt;
    efi_gop_mode *mode;
} efi_graphics_output_protocol;

typedef char check_gop_framebuffer_offset[(sizeof(void *) == 8 && __builtin_offsetof(efi_gop_mode, framebuffer_base) == 24) ? 1 : -1];

efi_status efi_locate_gop(efi_system_table *system_table, efi_graphics_output_protocol **gop);

#endif
