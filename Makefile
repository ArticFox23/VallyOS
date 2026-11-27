CC = clang
LD = lld-link
MKDIR = mkdir -p
RMDIR = rm -rf

SOURCE_DIR = boot/uefi
KERNEL_DIR = kernel
BUILD_DIR = build
EFI_DIR = $(BUILD_DIR)/EFI/BOOT

CFLAGS = --target=x86_64-pc-win32-coff \
         -ffreestanding \
         -fshort-wchar \
         -fno-stack-protector \
         -mno-red-zone \
         -Wall \
         -Wextra \
         -c

LDFLAGS = -subsystem:efi_application \
          -entry:efi_main \
          -nodefaultlib

OBJECTS = $(BUILD_DIR)/boot.obj $(BUILD_DIR)/console.obj $(BUILD_DIR)/gop.obj $(BUILD_DIR)/kernel.obj
OUTPUT = $(EFI_DIR)/BOOTX64.EFI

.PHONY: all clean

all: $(OUTPUT)

$(BUILD_DIR):
	$(MKDIR) $(BUILD_DIR)

$(EFI_DIR):
	$(MKDIR) $(EFI_DIR)

$(BUILD_DIR)/boot.obj: $(SOURCE_DIR)/boot.c $(SOURCE_DIR)/console.h $(SOURCE_DIR)/gop.h $(KERNEL_DIR)/boot_info.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $< -o $@

$(BUILD_DIR)/console.obj: $(SOURCE_DIR)/console.c $(SOURCE_DIR)/console.h $(SOURCE_DIR)/types.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $< -o $@

$(BUILD_DIR)/gop.obj: $(SOURCE_DIR)/gop.c $(SOURCE_DIR)/gop.h $(SOURCE_DIR)/console.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $< -o $@

$(BUILD_DIR)/kernel.obj: $(KERNEL_DIR)/main.c $(KERNEL_DIR)/boot_info.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(OUTPUT): $(OBJECTS) | $(EFI_DIR)
	$(LD) $(LDFLAGS) -out:$@ $(OBJECTS)

clean:
	$(RMDIR) $(BUILD_DIR)
