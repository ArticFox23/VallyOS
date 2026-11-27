#ifndef VALLY_CONSOLE_H
#define VALLY_CONSOLE_H

#include "types.h"

typedef struct {
    u8 foreground;
    u8 background;
} vally_theme;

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
    char unused[60];
    efi_simple_text_output_protocol *con_out;
} efi_system_table;

void console_apply_theme(efi_system_table *system_table, const vally_theme *theme);
void console_clear(efi_system_table *system_table);
void console_write(efi_system_table *system_table, efi_char16 *text);

#endif