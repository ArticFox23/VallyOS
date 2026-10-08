#ifndef VALLY_CONSOLE_H
#define VALLY_CONSOLE_H

#include "types.h"

typedef struct efi_simple_text_output_protocol {
    void *reset;
    efi_status (EFIAPI *output_string)(
        struct efi_simple_text_output_protocol *self,
        efi_char16 *text
    );
} efi_simple_text_output_protocol;

typedef struct {
    char unused[60];
    efi_simple_text_output_protocol *con_out;
} efi_system_table;

void console_write(efi_system_table *system_table, efi_char16 *text);

#endif