#ifndef VALLY_KERNEL_BOOT_INFO_H
#define VALLY_KERNEL_BOOT_INFO_H

typedef unsigned char  vally_u8;
typedef unsigned short vally_u16;
typedef unsigned int   vally_u32;
typedef unsigned long long vally_u64;

#define VALLY_BOOT_INFO_MAGIC 0x56414c4c59424f4fULL
#define VALLY_BOOT_INFO_VERSION 3

typedef struct {
    vally_u64 base_address;
    vally_u64 buffer_size;
    vally_u32 width;
    vally_u32 height;
    vally_u32 pixels_per_scanline;
    vally_u32 pixel_format;
} vally_framebuffer_info;

typedef struct {
    vally_u64 buffer;
    vally_u64 size;
    vally_u64 descriptor_size;
    vally_u32 descriptor_version;
    vally_u32 reserved;
} vally_memory_map_info;

#define VALLY_THEME_COUNT 4

typedef struct {
    vally_u64 magic;
    vally_u32 version;
    vally_u32 structure_size;
    vally_framebuffer_info framebuffer;
    vally_memory_map_info memory_map;
    vally_u32 theme_index;
    vally_u32 tpm2_interface_available;
} vally_boot_info;

int efi_save_theme(vally_u32 theme_index);
void kernel_main(const vally_boot_info *boot_info);

#endif
