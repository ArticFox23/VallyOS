#include "console.h"

void console_apply_theme(efi_system_table *system_table, const vally_theme *theme) {
    if (system_table == 0 || system_table->con_out == 0 || theme == 0 ||
        system_table->con_out->set_attribute == 0) {
        return;
    }

    u64 attribute = (u64)(theme->foreground & 0x0f) |
                    ((u64)(theme->background & 0x07) << 4);
    system_table->con_out->set_attribute(system_table->con_out, attribute);
}

void console_clear(efi_system_table *system_table) {
    if (system_table == 0 || system_table->con_out == 0 ||
        system_table->con_out->clear_screen == 0) {
        return;
    }

    system_table->con_out->clear_screen(system_table->con_out);
}

void console_write(efi_system_table *system_table, efi_char16 *text) {
    if (system_table == 0 || system_table->con_out == 0 || text == 0 ||
        system_table->con_out->output_string == 0) {
        return;
    }

    system_table->con_out->output_string(system_table->con_out, text);
}

efi_status console_read_key(efi_system_table *system_table, efi_input_key *key) {
    if (system_table == 0 || system_table->con_in == 0 || key == 0 ||
        system_table->con_in->read_key_stroke == 0) {
        return 1;
    }

    return system_table->con_in->read_key_stroke(system_table->con_in, key);
}