#ifndef VALLY_CONSOLE_H
#define VALLY_CONSOLE_H

#include "types.h"

typedef struct { u8 foreground; u8 background; } vally_theme;
typedef struct { u16 scan_code; efi_char16 unicode_char; } efi_input_key;
typedef struct { u32 data1; u16 data2; u16 data3; u8 data4[8]; } efi_guid;

typedef struct efi_simple_text_input_protocol {
    void *reset;
    efi_status (EFIAPI *read_key_stroke)(struct efi_simple_text_input_protocol *, efi_input_key *);
    void *wait_for_key;
} efi_simple_text_input_protocol;

typedef struct efi_simple_text_output_protocol {
    void *reset;
    efi_status (EFIAPI *output_string)(struct efi_simple_text_output_protocol *, efi_char16 *);
    void *test_string; void *query_mode; void *set_mode;
    efi_status (EFIAPI *set_attribute)(struct efi_simple_text_output_protocol *, u64);
    efi_status (EFIAPI *clear_screen)(struct efi_simple_text_output_protocol *);
} efi_simple_text_output_protocol;

typedef struct {
    u8 header[24];
    void *get_time; void *set_time; void *get_wakeup_time; void *set_wakeup_time;
    void *set_virtual_address_map; void *convert_pointer;
    efi_status (EFIAPI *get_variable)(efi_char16 *, efi_guid *, u32 *, usize *, void *);
    void *get_next_variable_name;
    efi_status (EFIAPI *set_variable)(efi_char16 *, efi_guid *, u32, usize, void *);
} efi_runtime_services;

typedef struct {
    u8 header[24];
    void *reserved_before_memory_map[4];
    efi_status (EFIAPI *get_memory_map)(usize *, void *, usize *, usize *, u32 *);
    efi_status (EFIAPI *allocate_pool)(u32, usize, void **);
    void *free_pool;
    void *reserved_to_wait[2];
    efi_status (EFIAPI *wait_for_event)(usize, void **, usize *);
    void *reserved_to_exit[14];
    efi_status (EFIAPI *exit_boot_services)(void *, usize);
    void *reserved_before_locate_protocol[12];
    efi_status (EFIAPI *locate_protocol)(efi_guid *, void *, void **);
} efi_boot_services;

typedef struct {
    char unused[40];
    void *console_in_handle;
    efi_simple_text_input_protocol *con_in;
    void *console_out_handle;
    efi_simple_text_output_protocol *con_out;
    void *standard_error_handle;
    void *std_err;
    efi_runtime_services *runtime_services;
    efi_boot_services *boot_services;
} efi_system_table;

typedef char efi_system_table_runtime_offset[(sizeof(void *) == 8 && __builtin_offsetof(efi_system_table, runtime_services) == 88) ? 1 : -1];
typedef char efi_boot_get_map_offset[(sizeof(void *) == 8 && __builtin_offsetof(efi_boot_services, get_memory_map) == 56) ? 1 : -1];
typedef char efi_boot_wait_offset[(sizeof(void *) == 8 && __builtin_offsetof(efi_boot_services, wait_for_event) == 96) ? 1 : -1];
typedef char efi_boot_exit_offset[(sizeof(void *) == 8 && __builtin_offsetof(efi_boot_services, exit_boot_services) == 216) ? 1 : -1];
typedef char efi_boot_locate_offset[(sizeof(void *) == 8 && __builtin_offsetof(efi_boot_services, locate_protocol) == 320) ? 1 : -1];

void console_apply_theme(efi_system_table *system_table, const vally_theme *theme);
void console_clear(efi_system_table *system_table);
void console_write(efi_system_table *system_table, efi_char16 *text);
efi_status console_read_key(efi_system_table *system_table, efi_input_key *key);
efi_status console_wait_for_key(efi_system_table *system_table);
efi_status theme_load(efi_system_table *system_table, u8 *theme_index);
efi_status theme_save(efi_system_table *system_table, u8 theme_index);

#endif
