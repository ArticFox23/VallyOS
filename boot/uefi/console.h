#ifndef VALLY_CONSOLE_H
#define VALLY_CONSOLE_H
#include "types.h"
typedef struct { u8 foreground, background; } vally_theme;
typedef struct { u16 scan_code; efi_char16 unicode_char; } efi_input_key;
typedef struct { u32 data1; u16 data2, data3; u8 data4[8]; } efi_guid;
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
    void *get_next_high_monotonic_count;
    void (EFIAPI *reset_system)(u32, efi_status, usize, void *);
} efi_runtime_services;
typedef struct {
    u8 header[24];
    void *reserved_before_memory_map[4];
    efi_status (EFIAPI *get_memory_map)(usize *, void *, usize *, usize *, u32 *);
    efi_status (EFIAPI *allocate_pool)(u32, usize, void **);
    efi_status (EFIAPI *free_pool)(void *);
    void *reserved_to_wait[2];
    efi_status (EFIAPI *wait_for_event)(usize, void **, usize *);
    void *reserved_to_handle_protocol[6];
    efi_status (EFIAPI *handle_protocol)(void *, efi_guid *, void **);
    void *reserved_to_load_image[5];
    efi_status (EFIAPI *load_image)(u8, void *, void *, void *, usize, void **);
    efi_status (EFIAPI *start_image)(void *, usize *, efi_char16 **);
    efi_status (EFIAPI *exit_image)(void *, efi_status, usize, efi_char16 *);
    efi_status (EFIAPI *unload_image)(void *);
    efi_status (EFIAPI *exit_boot_services)(void *, usize);
    void *reserved_before_locate_protocol[10];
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
typedef char check_runtime_get_variable_offset[(sizeof(void *) == 8 && __builtin_offsetof(efi_runtime_services, get_variable) == 72) ? 1 : -1];
typedef char check_runtime_set_variable_offset[(sizeof(void *) == 8 && __builtin_offsetof(efi_runtime_services, set_variable) == 88) ? 1 : -1];
typedef char check_system_boot_services_offset[(sizeof(void *) == 8 && __builtin_offsetof(efi_system_table, boot_services) == 96) ? 1 : -1];
typedef char check_handle_protocol_offset[(sizeof(void *) == 8 && __builtin_offsetof(efi_boot_services, handle_protocol) == 152) ? 1 : -1];
typedef char check_load_image_offset[(sizeof(void *) == 8 && __builtin_offsetof(efi_boot_services, load_image) == 200) ? 1 : -1];
typedef char check_exit_image_offset[(sizeof(void *) == 8 && __builtin_offsetof(efi_boot_services, exit_image) == 216) ? 1 : -1];
typedef char check_exit_boot_services_offset[(sizeof(void *) == 8 && __builtin_offsetof(efi_boot_services, exit_boot_services) == 232) ? 1 : -1];
typedef char check_locate_protocol_offset[(sizeof(void *) == 8 && __builtin_offsetof(efi_boot_services, locate_protocol) == 320) ? 1 : -1];
void console_apply_theme(efi_system_table *, const vally_theme *);
void console_clear(efi_system_table *);
void console_write(efi_system_table *, efi_char16 *);
efi_status console_read_key(efi_system_table *, efi_input_key *);
efi_status console_wait_for_key(efi_system_table *);
efi_status theme_load(efi_system_table *, u8 *);
efi_status theme_save(efi_system_table *, u8);
#endif
