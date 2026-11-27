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
    void *test_string;
    void *query_mode;
    void *set_mode;
    efi_status (EFIAPI *set_attribute)(struct efi_simple_text_output_protocol *, u64);
    efi_status (EFIAPI *clear_screen)(struct efi_simple_text_output_protocol *);
} efi_simple_text_output_protocol;

typedef struct {
    char unused[40];
    void *console_in_handle;
    efi_simple_text_input_protocol *con_in;
    void *console_out_handle;
    efi_simple_text_output_protocol *con_out;
    void *standard_error_handle;
    void *std_err;
    void *runtime_services;
} efi_system_table;

void console_apply_theme(efi_system_table *system_table, const vally_theme *theme);
void console_clear(efi_system_table *system_table);
void console_write(efi_system_table *system_table, efi_char16 *text);
efi_status console_read_key(efi_system_table *system_table, efi_input_key *key);
efi_status theme_load(efi_system_table *system_table, u8 *theme_index);
efi_status theme_save(efi_system_table *system_table, u8 theme_index);

#endif