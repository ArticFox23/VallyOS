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
typedef char check_efi_memory_descriptor_size[(sizeof(efi_memory_descriptor) == 40) ? 1 : -1];

static const vally_memory_map_info *memory_map;
static vally_u64 descriptor_count;
static vally_u64 descriptor_index;
static vally_u64 page_index;
static vally_u64 free_list;
static vally_u64 available_pages;
static vally_u64 total_pages;

static const efi_memory_descriptor *get_descriptor(vally_u64 index) {
    return (const efi_memory_descriptor *)(memory_map->buffer + index * memory_map->descriptor_size);
}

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
    free_list = 0;
    available_pages = 0;
    total_pages = 0;
    for (vally_u64 i = 0; i < descriptor_count; ++i) {
        const efi_memory_descriptor *descriptor = get_descriptor(i);
        if (descriptor->type == EFI_CONVENTIONAL_MEMORY) {
            vally_u64 pages = descriptor->number_of_pages;
            if (pages > (~(vally_u64)0) - total_pages) return 0;
            total_pages += pages;
            available_pages += pages;
        }
    }
    return available_pages != 0;
}

vally_u64 memory_alloc_pages(vally_u64 count) {
    if (count == 1) return memory_alloc_page();
    if (!memory_map || count == 0 || count > available_pages) return 0;

    while (descriptor_index < descriptor_count) {
        const efi_memory_descriptor *descriptor = get_descriptor(descriptor_index);
        if (descriptor->type != EFI_CONVENTIONAL_MEMORY) {
            ++descriptor_index;
            page_index = 0;
            continue;
        }

        if (page_index > descriptor->number_of_pages) return 0;
        vally_u64 remaining = descriptor->number_of_pages - page_index;
        if (count > remaining) return 0;

        vally_u64 address = descriptor->physical_start + page_index * PAGE_SIZE;
        if (address == 0) {
            ++page_index;
            --available_pages;
            continue;
        }
        page_index += count;
        available_pages -= count;
        return address;
    }
    return 0;
}

vally_u64 memory_alloc_page(void) {
    if (!memory_map || available_pages == 0) return 0;

    if (free_list) {
        vally_u64 address = free_list;
        free_list = *(volatile vally_u64 *)(vally_u64)address;
        --available_pages;
        return address;
    }

    while (descriptor_index < descriptor_count) {
        const efi_memory_descriptor *descriptor = get_descriptor(descriptor_index);
        if (descriptor->type == EFI_CONVENTIONAL_MEMORY && page_index < descriptor->number_of_pages) {
            vally_u64 address = descriptor->physical_start + page_index * PAGE_SIZE;
            ++page_index;
            --available_pages;
            if (address) return address;
            continue;
        }
        ++descriptor_index;
        page_index = 0;
    }
    return 0;
}

int memory_free_pages(vally_u64 address, vally_u64 count) {
    if (!memory_map || !address || !count || address % PAGE_SIZE ||
        count > (~(vally_u64)0) / PAGE_SIZE || count > total_pages - available_pages) return 0;

    vally_u64 bytes = count * PAGE_SIZE;
    if (address > (~(vally_u64)0) - bytes) return 0;

    int in_one_region = 0;
    for (vally_u64 i = 0; i < descriptor_count; ++i) {
        const efi_memory_descriptor *descriptor = get_descriptor(i);
        if (descriptor->type != EFI_CONVENTIONAL_MEMORY || address < descriptor->physical_start) continue;
        vally_u64 first_page = (address - descriptor->physical_start) / PAGE_SIZE;
        vally_u64 allocated_pages = i < descriptor_index
            ? descriptor->number_of_pages
            : (i == descriptor_index ? page_index : 0);
        if (first_page <= allocated_pages &&
            count <= allocated_pages - first_page) {
            in_one_region = 1;
            break;
        }
    }
    if (!in_one_region) return 0;

    for (vally_u64 i = 0; i < count; ++i) {
        vally_u64 page = address + i * PAGE_SIZE;
        for (vally_u64 node = free_list; node; node = *(volatile vally_u64 *)(vally_u64)node)
            if (node == page) return 0;
    }

    for (vally_u64 i = 0; i < count; ++i) {
        vally_u64 page = address + i * PAGE_SIZE;
        *(volatile vally_u64 *)(vally_u64)page = free_list;
        free_list = page;
    }
    available_pages += count;
    return 1;
}

int memory_free_page(vally_u64 address) {
    return memory_free_pages(address, 1);
}

vally_u64 memory_available_pages(void) {
    return available_pages;
}
