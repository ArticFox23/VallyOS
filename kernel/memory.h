#ifndef VALLY_MEMORY_H
#define VALLY_MEMORY_H
#include "boot_info.h"
int memory_init(const vally_boot_info *boot_info);
vally_u64 memory_alloc_page(void);
vally_u64 memory_alloc_pages(vally_u64 count);
int memory_free_page(vally_u64 address);
int memory_free_pages(vally_u64 address, vally_u64 count);
vally_u64 memory_available_pages(void);
vally_u64 memory_total_pages(void);
#endif
