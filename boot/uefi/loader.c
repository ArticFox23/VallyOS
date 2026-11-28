#include "loader.h"

#define EFI_FILE_MODE_READ 1
#define EFI_MEMORY_TYPE_LOADER_DATA 2
#define KERNEL_MAX_SIZE (4 * 1024 * 1024)

typedef struct {
    u32 revision;
    u32 padding;
    void *parent_handle;
    efi_system_table *system_table;
    void *device_handle;
    void *file_path;
    void *reserved;
    u32 load_options_size;
    u32 padding2;
    void *load_options;
    void *image_base;
    u64 image_size;
    u32 image_code_type;
    u32 image_data_type;
    void *unload;
} efi_loaded_image;

typedef struct efi_file_protocol efi_file_protocol;
struct efi_file_protocol {
    u64 revision;
    efi_status (EFIAPI *open)(efi_file_protocol *, efi_file_protocol **, efi_char16 *, u64, u64);
    efi_status (EFIAPI *close)(efi_file_protocol *);
    void *delete_file;
    efi_status (EFIAPI *read)(efi_file_protocol *, usize *, void *);
};

typedef struct {
    u64 revision;
    efi_status (EFIAPI *open_volume)(void *, efi_file_protocol **);
} efi_simple_file_system;

static efi_guid loaded_image_guid = {
    0x5b1b31a1, 0x9562, 0x11d2, {0x8e,0x3f,0x00,0xa0,0xc9,0x69,0x72,0x3b}
};
static efi_guid simple_file_system_guid = {
    0x964e5b22, 0x6459, 0x11d2, {0x8e,0x39,0x00,0xa0,0xc9,0x69,0x72,0x3b}
};

static efi_status read_kernel(efi_system_table *st, void *image_handle, void **buffer, usize *size) {
    efi_boot_services *bs = st->boot_services;
    efi_loaded_image *loaded = 0;
    efi_status status = bs->handle_protocol(image_handle, &loaded_image_guid, (void **)&loaded);
    if (status || !loaded || !loaded->device_handle) return status ? status : 1;

    efi_simple_file_system *fs = 0;
    status = bs->handle_protocol(loaded->device_handle, &simple_file_system_guid, (void **)&fs);
    if (status || !fs || !fs->open_volume) return status ? status : 1;

    efi_file_protocol *root = 0, *file = 0;
    status = fs->open_volume(fs, &root);
    if (status || !root || !root->open || !root->close) return status ? status : 1;
    static efi_char16 path[] = L"\\EFI\\VALLYOS\\KERNEL.EFI";
    status = root->open(root, &file, path, EFI_FILE_MODE_READ, 0);
    root->close(root);
    if (status || !file || !file->read || !file->close) return status ? status : 1;

    status = bs->allocate_pool(EFI_MEMORY_TYPE_LOADER_DATA, KERNEL_MAX_SIZE, buffer);
    if (status || !*buffer) { file->close(file); return status ? status : 1; }
    *size = KERNEL_MAX_SIZE;
    status = file->read(file, size, *buffer);
    file->close(file);
    if (status || *size == 0 || *size >= KERNEL_MAX_SIZE) {
        bs->free_pool(*buffer);
        *buffer = 0;
        return status ? status : 1;
    }
    return 0;
}

efi_status boot_start_kernel(void *image_handle, efi_system_table *system_table) {
    if (!image_handle || !system_table || !system_table->boot_services) return 1;
    efi_boot_services *bs = system_table->boot_services;
    if (!bs->handle_protocol || !bs->allocate_pool || !bs->free_pool ||
        !bs->load_image || !bs->start_image) return 1;

    void *image = 0;
    usize image_size = 0;
    efi_status status = read_kernel(system_table, image_handle, &image, &image_size);
    if (status) return status;

    void *kernel_handle = 0;
    status = bs->load_image(0, image_handle, 0, image, image_size, &kernel_handle);
    bs->free_pool(image);
    if (status || !kernel_handle) return status ? status : 1;

    usize exit_data_size = 0;
    efi_char16 *exit_data = 0;
    return bs->start_image(kernel_handle, &exit_data_size, &exit_data);
}
