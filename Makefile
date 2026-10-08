CC = clang
LD = lld-link

SOURCE_DIR = boot/uefi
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

SOURCES = $(SOURCE_DIR)/boot.c $(SOURCE_DIR)/console.c
OBJECTS = $(BUILD_DIR)/boot.obj $(BUILD_DIR)/console.obj
OUTPUT = $(EFI_DIR)/BOOTX64.EFI

all: $(OUTPUT)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(EFI_DIR):
	mkdir -p $(EFI_DIR)

$(BUILD_DIR)/boot.obj: $(SOURCE_DIR)/boot.c $(SOURCE_DIR)/console.h $(SOURCE_DIR)/types.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $< -o $@

$(BUILD_DIR)/console.obj: $(SOURCE_DIR)/console.c $(SOURCE_DIR)/console.h $(SOURCE_DIR)/types.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $< -o $@

$(OUTPUT): $(OBJECTS) | $(EFI_DIR)
	$(LD) $(LDFLAGS) -out:$@ $(OBJECTS)

clean:
	rm -rf $(BUILD_DIR)