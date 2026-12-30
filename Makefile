CC = clang
LD = lld-link
MKDIR = mkdir -p
RMDIR = rm -rf

SOURCE_DIR = boot/uefi
KERNEL_DIR = kernel
BUILD_DIR = build
EFI_DIR = $(BUILD_DIR)/EFI/BOOT
KERNEL_EFI_DIR = $(BUILD_DIR)/EFI/VALLYOS
ISO_ROOT = $(BUILD_DIR)/iso
EFI_BOOT_IMAGE = $(BUILD_DIR)/efiboot.img
ISO_IMAGE = $(BUILD_DIR)/VallyOS.iso

CFLAGS = --target=x86_64-pc-win32-coff \
         -ffreestanding \
         -fshort-wchar \
         -fno-stack-protector \
         -mno-red-zone \
         -Wall \
         -Wextra \
         -c

LDFLAGS = -subsystem:efi_application -nodefaultlib -opt:ref -opt:icf

BOOT_OBJECTS = $(BUILD_DIR)/boot.obj $(BUILD_DIR)/console.obj $(BUILD_DIR)/loader.obj
KERNEL_OBJECTS = $(BUILD_DIR)/kernel.obj $(BUILD_DIR)/memory.obj $(BUILD_DIR)/memory_utils.obj $(BUILD_DIR)/framebuffer.obj $(BUILD_DIR)/keyboard.obj $(BUILD_DIR)/kernel_entry.obj $(BUILD_DIR)/gop.obj
BOOT_OUTPUT = $(EFI_DIR)/BOOTX64.EFI
KERNEL_OUTPUT = $(KERNEL_EFI_DIR)/KERNEL.EFI

.PHONY: all clean iso
all: $(BOOT_OUTPUT) $(KERNEL_OUTPUT)

$(BUILD_DIR) $(EFI_DIR) $(KERNEL_EFI_DIR):
	$(MKDIR) $@

$(BUILD_DIR)/boot.obj: $(SOURCE_DIR)/boot.c $(SOURCE_DIR)/console.h $(SOURCE_DIR)/loader.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $< -o $@

$(BUILD_DIR)/console.obj: $(SOURCE_DIR)/console.c $(SOURCE_DIR)/console.h $(SOURCE_DIR)/types.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $< -o $@

$(BUILD_DIR)/loader.obj: $(SOURCE_DIR)/loader.c $(SOURCE_DIR)/loader.h $(SOURCE_DIR)/console.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $< -o $@

$(BUILD_DIR)/gop.obj: $(SOURCE_DIR)/gop.c $(SOURCE_DIR)/gop.h $(SOURCE_DIR)/console.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $< -o $@

$(BUILD_DIR)/kernel.obj: $(KERNEL_DIR)/main.c $(KERNEL_DIR)/boot_info.h $(KERNEL_DIR)/memory.h $(KERNEL_DIR)/framebuffer.h $(KERNEL_DIR)/keyboard.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $< -o $@

$(BUILD_DIR)/memory.obj: $(KERNEL_DIR)/memory.c $(KERNEL_DIR)/memory.h $(KERNEL_DIR)/boot_info.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/memory_utils.obj: $(KERNEL_DIR)/memory_utils.c $(KERNEL_DIR)/memory_utils.h $(KERNEL_DIR)/boot_info.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/framebuffer.obj: $(KERNEL_DIR)/framebuffer.c $(KERNEL_DIR)/framebuffer.h $(KERNEL_DIR)/boot_info.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/keyboard.obj: $(KERNEL_DIR)/keyboard.c $(KERNEL_DIR)/keyboard.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/kernel_entry.obj: $(KERNEL_DIR)/efi_entry.c $(KERNEL_DIR)/boot_info.h $(SOURCE_DIR)/gop.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BOOT_OUTPUT): $(BOOT_OBJECTS) | $(EFI_DIR)
	$(LD) $(LDFLAGS) -entry:efi_main -out:$@ $(BOOT_OBJECTS)

$(KERNEL_OUTPUT): $(KERNEL_OBJECTS) | $(KERNEL_EFI_DIR)
	$(LD) $(LDFLAGS) -entry:efi_main -out:$@ $(KERNEL_OBJECTS)

iso: all
	@command -v dd >/dev/null 2>&1 || { echo "Missing ISO tool: dd"; exit 1; }
	@command -v mkfs.fat >/dev/null 2>&1 || { echo "Missing ISO tool: mkfs.fat"; exit 1; }
	@command -v mmd >/dev/null 2>&1 || { echo "Missing ISO tool: mmd"; exit 1; }
	@command -v mcopy >/dev/null 2>&1 || { echo "Missing ISO tool: mcopy"; exit 1; }
	@command -v xorriso >/dev/null 2>&1 || { echo "Missing ISO tool: xorriso"; exit 1; }
	@mkdir -p $(ISO_ROOT)/boot $(ISO_ROOT)/EFI/BOOT $(ISO_ROOT)/EFI/VALLYOS
	@dd if=/dev/zero of=$(EFI_BOOT_IMAGE) bs=1M count=31 status=none
	@mkfs.fat -F 32 $(EFI_BOOT_IMAGE)
	@mmd -i $(EFI_BOOT_IMAGE) ::/EFI
	@mmd -i $(EFI_BOOT_IMAGE) ::/EFI/BOOT ::/EFI/VALLYOS
	@mcopy -i $(EFI_BOOT_IMAGE) $(BOOT_OUTPUT) ::/EFI/BOOT/BOOTX64.EFI
	@mcopy -i $(EFI_BOOT_IMAGE) $(KERNEL_OUTPUT) ::/EFI/VALLYOS/KERNEL.EFI
	@cp $(EFI_BOOT_IMAGE) $(ISO_ROOT)/boot/efiboot.img
	@cp $(BOOT_OUTPUT) $(ISO_ROOT)/EFI/BOOT/BOOTX64.EFI
	@cp $(KERNEL_OUTPUT) $(ISO_ROOT)/EFI/VALLYOS/KERNEL.EFI
	@xorriso -as mkisofs -R -J -V VALLYOS -o $(ISO_IMAGE) -eltorito-alt-boot -e boot/efiboot.img -no-emul-boot $(ISO_ROOT)
	@echo "Created $(ISO_IMAGE)"

clean:
	$(RMDIR) $(BUILD_DIR)
