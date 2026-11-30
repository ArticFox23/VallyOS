#ifndef VALLY_FS_H
#define VALLY_FS_H

#include "boot_info.h"

#define VALLY_FS_NAME_CAPACITY 24

typedef struct {
    char name[VALLY_FS_NAME_CAPACITY];
    vally_u32 size;
    vally_u32 is_directory;
} vally_fs_entry;

int fs_init(void);
int fs_is_disk_backed(void);
vally_u32 fs_list(const char *directory, vally_fs_entry *entries, vally_u32 capacity);
vally_u32 fs_append(const char *directory, const char *name, const char *buffer, vally_u32 length);
vally_u32 fs_read(const char *directory, const char *name, char *buffer, vally_u32 capacity);
vally_u32 fs_write(const char *directory, const char *name, const char *buffer, vally_u32 length);
vally_u64 fs_bytes_read(void);
vally_u64 fs_bytes_written(void);

#endif
