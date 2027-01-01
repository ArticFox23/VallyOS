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
#define VALLY_USER_NAME_CAPACITY 16
#define VALLY_USER_MAGIC 0x56555352U
#define VALLY_USER_VERSION 2
#define VALLY_PASSWORD_SALT_SIZE 16
#define VALLY_PASSWORD_HASH_SIZE 32
#define VALLY_PASSWORD_ITERATIONS 600000U
#define VALLY_USER_LIMIT 8

typedef struct {
    vally_u32 magic;
    vally_u32 version;
    char username[VALLY_USER_NAME_CAPACITY];
    vally_u64 password_hash; /* Legacy v1 only, cleared after upgrade. */
    vally_u8 salt[VALLY_PASSWORD_SALT_SIZE];
    vally_u8 derived[VALLY_PASSWORD_HASH_SIZE];
    vally_u32 iterations, reserved;
} vally_user_record;

typedef struct {
    vally_u16 year;
    vally_u8 month, day, hour, minute, second, pad1;
    vally_u32 nanosecond;
    short timezone;
    vally_u8 daylight, pad2;
} vally_system_time;

#define VALLY_CALENDAR_EVENT_CAPACITY 8
#define VALLY_CALENDAR_TITLE_CAPACITY 40
typedef struct {
    vally_u32 date_key;
    char title[VALLY_CALENDAR_TITLE_CAPACITY];
} vally_calendar_event;

#define VALLY_CRASH_MAGIC 0x56435253U
#define VALLY_CRASH_VERSION 1U
typedef struct {
    vally_u32 magic,version,vector,context;
    vally_u64 error_code,instruction_pointer,flags,cr2,uptime_ms;
} vally_crash_record;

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
vally_u32 efi_load_language(void);
int efi_save_language(vally_u32 language);
vally_u32 efi_load_region(void);
int efi_save_region(vally_u32 region);
vally_u32 efi_load_performance(void);
int efi_save_performance(vally_u32 profile);
int efi_get_time(vally_system_time *time);
int efi_set_time(const vally_system_time *time);
void efi_reset_system(vally_u32 reset_type);
int efi_load_update_state(void *state,vally_u32 size);
int efi_save_update_state(const void *state,vally_u32 size);
int efi_suspend_system(void);
int efi_save_crash_record(const vally_crash_record *record);
int efi_load_crash_record(vally_crash_record *record);
int efi_clear_crash_record(void);
vally_u32 efi_load_users(vally_user_record *users,vally_u32 capacity);
int efi_save_users(const vally_user_record *users,vally_u32 count);
vally_u32 efi_load_note(char *buffer,vally_u32 capacity);
int efi_save_note(const char *buffer,vally_u32 length);
vally_u32 efi_load_calendar_events(vally_calendar_event *events,vally_u32 capacity);
int efi_save_calendar_events(const vally_calendar_event *events,vally_u32 count);
void kernel_main(const vally_boot_info *boot_info);

#endif
