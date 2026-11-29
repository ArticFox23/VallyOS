#include "memory.h"

#define EFI_CONVENTIONAL_MEMORY 7
#define PAGE_SIZE 4096
#define MAX_MEMORY_REGIONS 512

typedef struct {
    vally_u32 type;
    vally_u32 padding;
    vally_u64 physical_start;
    vally_u64 virtual_start;
    vally_u64 number_of_pages;
    vally_u64 attributes;
} efi_memory_descriptor;
typedef char check_efi_memory_descriptor_size[(sizeof(efi_memory_descriptor) == 40) ? 1 : -1];

typedef struct {
    vally_u64 start;
    vally_u64 pages;
    vally_u64 allocated;
} memory_region;

/* Fixed storage keeps allocator setup independent of dynamic allocation. */
static memory_region regions[MAX_MEMORY_REGIONS];
static vally_u64 region_count;
static const vally_memory_map_info *memory_map;
static vally_u64 descriptor_count;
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
        map->descriptor_version != 1 || map->size == 0 ||
        map->size % map->descriptor_size != 0) return 0;

    memory_map = map;
    descriptor_count = map->size / map->descriptor_size;
    region_count = 0;
    free_list = 0;
    available_pages = 0;
    total_pages = 0;

    for (vally_u64 i = 0; i < descriptor_count; ++i) {
        const efi_memory_descriptor *descriptor = get_descriptor(i);
        if (descriptor->type != EFI_CONVENTIONAL_MEMORY || descriptor->number_of_pages == 0) continue;
        if (region_count == MAX_MEMORY_REGIONS) return 0;

        vally_u64 start = descriptor->physical_start;
        vally_u64 pages = descriptor->number_of_pages;
        if (start == 0) {
            start = PAGE_SIZE;
            --pages;
        }
        if (pages == 0 || pages > (~(vally_u64)0) - total_pages) continue;

        regions[region_count++] = (memory_region){ start, pages, 0 };
        total_pages += pages;
        available_pages += pages;
    }
    return region_count != 0;
}

static vally_u64 take_free_run(vally_u64 count) {
    vally_u64 previous = 0;
    vally_u64 node = free_list;

    while (node) {
        vally_u64 current = node;
        vally_u64 tail = node;
        vally_u64 found = 1;
        for (vally_u64 i = 1; i < count; ++i) {
            if (tail < PAGE_SIZE) { found = 0; break; }
            vally_u64 next = *(volatile vally_u64 *)(vally_u64)tail;
            if (next != tail - PAGE_SIZE) { found = 0; break; }
            tail = next;
        }

        if (found) {
            vally_u64 after = *(volatile vally_u64 *)(vally_u64)tail;
            if (previous) *(volatile vally_u64 *)(vally_u64)previous = after;
            else free_list = after;
            available_pages -= count;
            return current - (count - 1) * PAGE_SIZE;
        }

        previous = node;
        node = *(volatile vally_u64 *)(vally_u64)node;
    }
    return 0;
}

vally_u64 memory_alloc_pages(vally_u64 count) {
    if (count == 0 || count > available_pages) return 0;
    vally_u64 reused = take_free_run(count);
    if (reused) return reused;

    for (vally_u64 i = 0; i < region_count; ++i) {
        memory_region *region = &regions[i];
        if (count > region->pages - region->allocated) continue;
        vally_u64 address = region->start + region->allocated * PAGE_SIZE;
        region->allocated += count;
        available_pages -= count;
        return address;
    }
    return 0;
}

vally_u64 memory_alloc_page(void) {
    return memory_alloc_pages(1);
}

int memory_free_pages(vally_u64 address, vally_u64 count) {
    if (!address || !count || address % PAGE_SIZE ||
        count > (~(vally_u64)0) / PAGE_SIZE ||
        count > total_pages - available_pages) return 0;

    vally_u64 bytes = count * PAGE_SIZE;
    if (address > (~(vally_u64)0) - bytes) return 0;

    int allocated_region = 0;
    for (vally_u64 i = 0; i < region_count; ++i) {
        memory_region *region = &regions[i];
        if (address < region->start) continue;
        vally_u64 first = (address - region->start) / PAGE_SIZE;
        if (first < region->allocated && count <= region->allocated - first) {
            allocated_region = 1;
            break;
        }
    }
    if (!allocated_region) return 0;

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

vally_u64 memory_total_pages(void) {
    return total_pages;
}
