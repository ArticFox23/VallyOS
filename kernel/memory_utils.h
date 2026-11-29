#ifndef VALLY_MEMORY_UTILS_H
#define VALLY_MEMORY_UTILS_H
#include "boot_info.h"
void *vally_memset(void *destination, vally_u8 value, vally_u64 size);
void *vally_memcpy(void *destination, const void *source, vally_u64 size);
void *memset(void *destination, int value, vally_u64 size);
void *memcpy(void *destination, const void *source, vally_u64 size);
#endif
