#include "memory.h"

#define EFI_CONVENTIONAL_MEMORY 7
#define PAGE_SIZE 4096

typedef struct {
    vally_u32 type;
    vally_u32 padding;
    vally_u64 physical_start;
    vally_u64 virtual_start;
    vally_u64 number_of_pages;
    vally_u64 attributes;
} efi_memory_descriptor;

static const vally_memory_map_info *memory_map;
static vally_u64 descriptor_count;
static vally_u64 descriptor_index;
static vally_u64 page_index;

int memory_init(const vally_boot_info *boot_info) {
    if (!boot_info || boot_info->magic != VALLY_BOOT_INFO_MAGIC ||
        boot_info->version != VALLY_BOOT_INFO_VERSION ||
        boot_info->structure_size < sizeof(*boot_info)) return 0;

    const vally_memory_map_info *map = &boot_info->memory_map;
    if (!map->buffer || map->descriptor_size < sizeof(efi_memory_descriptor) ||
        map->descriptor_version != 1 || map->size % map->descriptor_size != 0) return 0;

    memory_map = map;
    descriptor_count = map->size / map->descriptor_size;
    descriptor_index = 0;
    page_index = 0;
    return descriptor_count != 0;
}

vally_u64 memory_alloc_page(void) {
    if (!memory_map) return 0;

    while (descriptor_index < descriptor_count) {
        const efi_memory_descriptor *descriptor =
            (const efi_memory_descriptor *)(memory_map->buffer + descriptor_index * memory_map->descriptor_size);

        if (descriptor->type == EFI_CONVENTIONAL_MEMORY && page_index < descriptor->number_of_pages) {
            vally_u64 address = descriptor->physical_start + page_index * PAGE_SIZE;
            ++page_index;
            if (address != 0) return address;
            continue;
        }
        ++descriptor_index;
        page_index = 0;
    }
    return 0;
}
