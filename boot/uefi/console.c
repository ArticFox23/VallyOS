#include "console.h"

#define EFI_NOT_FOUND 0x800000000000000eULL
#define EFI_BUFFER_TOO_SMALL 0x8000000000000005ULL
#define EFI_VARIABLE_NON_VOLATILE 0x00000001
#define EFI_VARIABLE_BOOTSERVICE_ACCESS 0x00000002
#define EFI_VARIABLE_RUNTIME_ACCESS 0x00000004
#define EFI_VARIABLE_FLAGS (EFI_VARIABLE_NON_VOLATILE | EFI_VARIABLE_BOOTSERVICE_ACCESS | EFI_VARIABLE_RUNTIME_ACCESS)

static efi_guid theme_guid = { 0x73564c56, 0x4f53, 0x4f53, {0x91,0x2a,0x56,0x41,0x4c,0x4c,0x59,0x01} };
static efi_char16 theme_variable_name[] = L"VallyOSTheme";

void console_apply_theme(efi_system_table *system_table, const vally_theme *theme) {
    if (!system_table || !system_table->con_out || !theme || !system_table->con_out->set_attribute) return;
    u64 attribute = (u64)(theme->foreground & 0x0f) | ((u64)(theme->background & 0x07) << 4);
    system_table->con_out->set_attribute(system_table->con_out, attribute);
}

void console_clear(efi_system_table *system_table) {
    if (system_table && system_table->con_out && system_table->con_out->clear_screen)
        system_table->con_out->clear_screen(system_table->con_out);
}

void console_write(efi_system_table *system_table, efi_char16 *text) {
    if (system_table && system_table->con_out && text && system_table->con_out->output_string)
        system_table->con_out->output_string(system_table->con_out, text);
}

efi_status console_read_key(efi_system_table *system_table, efi_input_key *key) {
    if (!system_table || !system_table->con_in || !key || !system_table->con_in->read_key_stroke) return 1;
    return system_table->con_in->read_key_stroke(system_table->con_in, key);
}

efi_status console_wait_for_key(efi_system_table *system_table) {
    if (!system_table || !system_table->con_in || !system_table->con_in->wait_for_key ||
        !system_table->boot_services || !system_table->boot_services->wait_for_event) return 1;
    void *event = system_table->con_in->wait_for_key;
    usize event_index = 0;
    return system_table->boot_services->wait_for_event(1, &event, &event_index);
}

efi_status theme_load(efi_system_table *system_table, u8 *theme_index) {
    if (!system_table || !system_table->runtime_services || !theme_index ||
        !system_table->runtime_services->get_variable) return 1;
    u32 attributes = 0;
    usize size = sizeof(*theme_index);
    efi_status status = system_table->runtime_services->get_variable(
        theme_variable_name, &theme_guid, &attributes, &size, theme_index);
    if (status == 0 && size != sizeof(*theme_index)) return EFI_BUFFER_TOO_SMALL;
    if (status == EFI_NOT_FOUND || status == EFI_BUFFER_TOO_SMALL) return status;
    return status;
}

efi_status theme_save(efi_system_table *system_table, u8 theme_index) {
    if (!system_table || !system_table->runtime_services ||
        !system_table->runtime_services->set_variable) return 1;
    return system_table->runtime_services->set_variable(
        theme_variable_name, &theme_guid, EFI_VARIABLE_FLAGS, sizeof(theme_index), &theme_index);
}
