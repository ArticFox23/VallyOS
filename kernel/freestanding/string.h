#ifndef VALLY_FREESTANDING_STRING_H
#define VALLY_FREESTANDING_STRING_H

#include "../boot_info.h"

void *memcpy(void *destination, const void *source, vally_u64 size);
void *memmove(void *destination, const void *source, vally_u64 size);
void *memset(void *destination, int value, vally_u64 size);
int memcmp(const void *left, const void *right, vally_u64 size);
vally_u64 strlen(const char *text);

#endif
