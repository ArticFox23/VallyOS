#include "console.h"

void console_write(efi_system_table *system_table, efi_char16 *text) {
    if (system_table == 0 || system_table->con_out == 0) {
        return;
    }

    system_table->con_out->output_string(
        system_table->con_out,
        text
    );
}