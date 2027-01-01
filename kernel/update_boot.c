#include "update_boot.h"
#include "update.h"
#include "update_key.h"
#include "fs.h"
#include "ide_disk.h"

/* Layout of EFI_LOADED_IMAGE_PROTOCOL (same as boot/uefi/loader.c). */
typedef struct {
    u32 revision; u32 padding; void *parent_handle; efi_system_table *system_table;
    void *device_handle; void *file_path; void *reserved;
    u32 load_options_size; u32 padding2; void *load_options;
    void *image_base; u64 image_size; u32 image_code_type; u32 image_data_type; void *unload;
} chain_loaded_image;

static efi_guid loaded_image_guid = {
    0x5b1b31a1, 0x9562, 0x11d2, {0x8e,0x3f,0x00,0xa0,0xc9,0x69,0x72,0x3b}
};
/* Passed to the update image so it knows it was started by this loader and which slot it is. */
static const char slot_options[2][9] = {"VUSSLOT0", "VUSSLOT1"};
static const char *const slot_files[2][3] = {{"VUS0.EFI","VUS0.SIG","VUS0.VUS"},{"VUS1.EFI","VUS1.SIG","VUS1.VUS"}};
static int booted_slot = -1;

int vus_boot_slot(void) { return booted_slot; }

static void debug_text(const char *text) {
    while (*text) { vally_u8 b = (vally_u8)*text++; __asm__ volatile("outb %0, %1" : : "a"(b), "Nd"((vally_u16)0x00e9)); }
}
static int names_equal(const char *a, const char *b) {
    while (*a && *a == *b) { ++a; ++b; }
    return !*a && !*b;
}
static vally_u32 le32(const vally_u8 *p) {
    return (vally_u32)p[0] | ((vally_u32)p[1] << 8) | ((vally_u32)p[2] << 16) | ((vally_u32)p[3] << 24);
}
static void to_vki(const vus_boot_state *s, vki_state *v) {
    v->confirmed_version = s->confirmed_version; v->candidate_version = s->candidate_version;
    v->confirmed_slot = s->confirmed_slot; v->candidate_slot = s->candidate_slot; v->trial = s->trial;
}
static void from_vki(vus_boot_state *s, const vki_state *v) {
    s->confirmed_version = v->confirmed_version; s->candidate_version = v->candidate_version;
    s->confirmed_slot = v->confirmed_slot; s->candidate_slot = v->candidate_slot; s->trial = v->trial;
}
static vally_u32 file_size(const char *name) {
    vally_fs_entry entries[32];
    vally_u32 count = fs_list("DOCUMENTS", entries, 32);
    for (vally_u32 i = 0; i < count; ++i)
        if (!entries[i].is_directory && names_equal(entries[i].name, name)) return entries[i].size;
    return 0;
}

/* Reads, verifies and starts one slot. Returns 0 only if the image could not be started. */
static int start_slot(void *image_handle, efi_system_table *st, vally_u32 slot, vally_u32 version, vally_u32 minimum) {
    efi_boot_services *bs = st->boot_services;
    vally_u8 manifest[VUS_MANIFEST_BYTES], signature[VUS_SIGNATURE_BYTES];
    vally_u32 size = file_size(slot_files[slot][0]);
    if (!size || size > 32U * 1024U * 1024U || size > fs_max_file_size()) return -1;
    if (fs_read("DOCUMENTS", slot_files[slot][2], (char *)manifest, sizeof(manifest)) != sizeof(manifest) ||
        fs_read("DOCUMENTS", slot_files[slot][1], (char *)signature, sizeof(signature)) != sizeof(signature) ||
        le32(manifest + 4) != version) return -1;
    void *buffer = 0;
    if (bs->allocate_pool(2, size, &buffer) || !buffer) return 0;
    if (fs_read("DOCUMENTS", slot_files[slot][0], (char *)buffer, size) != size ||
        !vus_verify(manifest, signature, vally_update_public_key, buffer, size, minimum)) {
        bs->free_pool(buffer);
        return -1;
    }
    void *handle = 0;
    efi_status status = bs->load_image(0, image_handle, 0, buffer, size, &handle);
    bs->free_pool(buffer);
    if (status || !handle) return 0;
    chain_loaded_image *loaded = 0;
    if (bs->handle_protocol(handle, &loaded_image_guid, (void **)&loaded) || !loaded) return 0;
    loaded->load_options = (void *)slot_options[slot];
    loaded->load_options_size = sizeof(slot_options[slot]);
    debug_text(slot ? "VALLY_UPDATE_CHAIN slot=1\n" : "VALLY_UPDATE_CHAIN slot=0\n");
    usize exit_size = 0; efi_char16 *exit_data = 0;
    bs->start_image(handle, &exit_size, &exit_data);
    return 0;      /* only reached when the image returned instead of taking over */
}

void vus_chain_boot(void *image_handle, efi_system_table *st) {
    if (!image_handle || !st || !st->boot_services) return;
    efi_boot_services *bs = st->boot_services;
    if (!bs->handle_protocol || !bs->allocate_pool || !bs->free_pool || !bs->load_image || !bs->start_image) return;

    chain_loaded_image *self = 0;
    if (bs->handle_protocol(image_handle, &loaded_image_guid, (void **)&self) == 0 && self && self->load_options &&
        self->load_options_size == sizeof(slot_options[0])) {
        const char *o = (const char *)self->load_options;
        if (o[0]=='V'&&o[1]=='U'&&o[2]=='S'&&o[3]=='S'&&o[4]=='L'&&o[5]=='O'&&o[6]=='T'&&(o[7]=='0'||o[7]=='1')) {
            booted_slot = o[7] - '0';       /* we are the update image: just continue booting */
            return;
        }
    }
    if (vally_update_public_key[0] != 4) return;            /* no trusted key in this build */
    vus_boot_state s;
    if (!efi_load_update_state(&s, sizeof(s)) || s.magic != VUS_STATE_MAGIC) return;
    if (!s.installed && !s.trial) return;                   /* nothing installed or staged: do not touch the disk */
    if (s.confirmed_slot > 1 || s.candidate_slot > 1 || s.trial > 2) return;

    /* A newer boot-media kernel (fresh ISO) supersedes an older installed update. */
    if (s.installed && VALLY_BUILD_VERSION >= s.confirmed_version) {
        s.installed = 0; s.confirmed_slot = 0; s.confirmed_version = VALLY_BUILD_VERSION;
    }
    if (s.trial && s.candidate_version <= s.confirmed_version) {
        s.trial = 0; s.candidate_version = 0; s.candidate_slot = s.confirmed_slot;
    }
    vki_state v; to_vki(&s, &v);
    int pick = vki_select(&v);         /* trial 1 -> 2 (candidate), trial 2 -> 0 (previous try failed: roll back) */
    if (pick < 0) { s.trial = 0; s.candidate_version = 0; s.candidate_slot = s.confirmed_slot; efi_save_update_state(&s, sizeof(s)); return; }
    from_vki(&s, &v);
    int trial_boot = s.trial == 2;
    if (!trial_boot && !s.installed) { efi_save_update_state(&s, sizeof(s)); return; }   /* back on the boot-media kernel */
    efi_save_update_state(&s, sizeof(s));                   /* persisted BEFORE starting: a crash means rollback */

    ide_disk_init();
    fs_init();
    if (!fs_is_disk_backed()) return;
    vally_u32 version = trial_boot ? s.candidate_version : s.confirmed_version;
    vally_u32 minimum = trial_boot ? s.confirmed_version : (version ? version - 1 : 0);
    int result = start_slot(image_handle, st, (vally_u32)pick, version, minimum);
    if (result < 0 && trial_boot) {                        /* candidate unreadable or not authentic: discard it */
        s.trial = 0; s.candidate_version = 0; s.candidate_slot = s.confirmed_slot;
        efi_save_update_state(&s, sizeof(s));
        debug_text("VALLY_UPDATE_REJECTED\n");
    } else if (result < 0) {
        debug_text("VALLY_UPDATE_INSTALLED_IMAGE_INVALID\n");
    }
}
