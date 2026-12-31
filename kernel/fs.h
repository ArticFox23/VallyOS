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
vally_u32 fs_debug_status(void);
vally_u32 fs_max_file_size(void);
vally_u32 fs_list(const char *directory, vally_fs_entry *entries, vally_u32 capacity);
vally_u32 fs_append(const char *directory, const char *name, const char *buffer, vally_u32 length);
vally_u32 fs_read_at(const char *directory,const char *name,vally_u32 offset,char *buffer,vally_u32 capacity);
int fs_restore(const char *name);
int fs_restore_version(const char *directory,const char *name);
int fs_has_history(const char *directory,const char *name);
vally_u32 fs_read(const char *directory, const char *name, char *buffer, vally_u32 capacity);
vally_u32 fs_write(const char *directory, const char *name, const char *buffer, vally_u32 length);
int fs_copy(const char *source_directory,const char *source_name,const char *destination_directory,const char *destination_name);
int fs_move(const char *source_directory,const char *source_name,const char *destination_directory);
int fs_delete(const char *directory,const char *name);
int fs_create_directory(const char *parent,const char *name);
int fs_get_parent_directory(const char *directory,char *parent,vally_u32 capacity);
int fs_rename(const char *directory,const char *old_name,const char *new_name);
vally_u64 fs_bytes_read(void);
vally_u64 fs_bytes_written(void);

#endif
