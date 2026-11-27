#ifndef VALLY_MEMORY_H
#define VALLY_MEMORY_H
#include "boot_info.h"
int memory_init(const vally_boot_info *boot_info);
vally_u64 memory_alloc_page(void);
#endif
