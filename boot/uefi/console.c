#include "console.h"

#define EFI_NOT_FOUND 0x800000000000000eULL
#define EFI_BUFFER_TOO_SMALL 0x8000000000000005ULL
#define EFI_VARIABLE_FLAGS 7

typedef struct {
    u8 header[24];
    void *reserved[6];
    efi_status (EFIAPI *get_variable)(efi_char16 *, efi_guid *, u32 *, usize *, void *);
    void *get_next_variable_name;
    efi_status (EFIAPI *set_variable)(efi_char16 *, efi_guid *, u32, usize, void *);
} efi_runtime_services_prefix;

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

efi_status theme_load(efi_system_table *system_table, u8 *theme_index) {
    if (!system_table || !system_table->runtime_services || !theme_index) return 1;
    efi_runtime_services_prefix *runtime = (efi_runtime_services_prefix *)system_table->runtime_services;
    if (!runtime->get_variable) return 1;
    u32 attributes = 0;
    usize size = sizeof(*theme_index);
    efi_status status = runtime->get_variable(theme_variable_name, &theme_guid, &attributes, &size, theme_index);
    if (status == EFI_NOT_FOUND || status == EFI_BUFFER_TOO_SMALL) return status;
    return status;
}

efi_status theme_save(efi_system_table *system_table, u8 theme_index) {
    if (!system_table || !system_table->runtime_services) return 1;
    efi_runtime_services_prefix *runtime = (efi_runtime_services_prefix *)system_table->runtime_services;
    if (!runtime->set_variable) return 1;
    return runtime->set_variable(theme_variable_name, &theme_guid, EFI_VARIABLE_FLAGS, sizeof(theme_index), &theme_index);
}
