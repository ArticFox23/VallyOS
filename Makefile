CC = clang
LD = lld-link
MKDIR = mkdir -p
RMDIR = rm -rf

SOURCE_DIR = boot/uefi
KERNEL_DIR = kernel
BUILD_DIR = build
ISO_ROOT = $(BUILD_DIR)/iso
ISO_IMAGE = $(BUILD_DIR)/VallyOS.iso
EFI_BOOT_IMAGE = $(BUILD_DIR)/efiboot.img
EFI_DIR = $(BUILD_DIR)/EFI/BOOT
KERNEL_EFI_DIR = $(BUILD_DIR)/EFI/VALLYOS

# Monotonic build number compiled into the kernel; CI passes the run number.
VALLY_BUILD_VERSION ?= 0

CFLAGS = --target=x86_64-pc-win32-coff \
         -ffreestanding -DVALLY_BUILD_VERSION=$(VALLY_BUILD_VERSION)U $(EXTRA_CFLAGS) \
         -fshort-wchar \
         -fno-stack-protector \
         -mno-red-zone \
         -mno-stack-arg-probe \
         -Wall \
         -Wextra \
         -c

LDFLAGS = -subsystem:efi_application -nodefaultlib -opt:ref -opt:icf

BOOT_OBJECTS = $(BUILD_DIR)/boot.obj $(BUILD_DIR)/console.obj $(BUILD_DIR)/loader.obj
KERNEL_OBJECTS = $(BUILD_DIR)/camera.obj $(BUILD_DIR)/hda.obj $(BUILD_DIR)/audio.obj $(BUILD_DIR)/process.obj $(BUILD_DIR)/process_entry.obj $(BUILD_DIR)/kernel.obj $(BUILD_DIR)/interrupts.obj $(BUILD_DIR)/memory.obj $(BUILD_DIR)/memory_utils.obj $(BUILD_DIR)/ide_disk.obj $(BUILD_DIR)/partition.obj $(BUILD_DIR)/pcnet.obj $(BUILD_DIR)/network.obj $(BUILD_DIR)/framebuffer.obj $(BUILD_DIR)/keyboard.obj $(BUILD_DIR)/mouse.obj $(BUILD_DIR)/fs.obj $(BUILD_DIR)/kernel_entry.obj $(BUILD_DIR)/password.obj $(BUILD_DIR)/gop.obj $(BUILD_DIR)/ca_roots.obj $(BUILD_DIR)/tls.obj $(BUILD_DIR)/web.obj $(BUILD_DIR)/github_logs.obj $(BEARSSL_OBJECTS)
KERNEL_OBJECTS += $(BUILD_DIR)/usb_ohci.obj $(BUILD_DIR)/vault.obj $(BUILD_DIR)/update.obj $(BUILD_DIR)/vems.obj
KERNEL_OBJECTS += $(BUILD_DIR)/web_worker.obj $(BUILD_DIR)/web_switch.obj
KERNEL_OBJECTS += $(BUILD_DIR)/usb_uvc.obj $(BUILD_DIR)/xhci.obj $(BUILD_DIR)/update_stage.obj $(BUILD_DIR)/update_boot.obj $(BUILD_DIR)/update_client.obj
BOOT_OUTPUT = $(EFI_DIR)/BOOTX64.EFI
KERNEL_OUTPUT = $(KERNEL_EFI_DIR)/KERNEL.EFI
BEARSSL_DIR = third_party/bearssl
BEARSSL_COMMIT = 3c040368f6791553610e362401db1efff4b4c5b8
BEARSSL_CFLAGS = -DBR_MSC=0 -DBR_USE_WIN32_TIME=0 -DBR_USE_WIN32_RAND=0 -DBR_USE_UNIX_TIME=0 -DBR_USE_URANDOM=0 -DBR_USE_GETENTROPY=0 -DBR_AES_X86NI=0 -ffunction-sections -fdata-sections
ifeq ($(wildcard $(BEARSSL_DIR)/inc/bearssl.h),)
BEARSSL_SOURCES =
BEARSSL_OBJECTS =
else
BEARSSL_SOURCES = $(shell find $(BEARSSL_DIR)/src -type f -name '*.c' ! -name 'sysrng.c')
BEARSSL_OBJECTS = $(patsubst $(BEARSSL_DIR)/src/%.c,$(BUILD_DIR)/bearssl/%.obj,$(BEARSSL_SOURCES))
endif

.PHONY: all clean iso test
ifeq ($(MAKECMDGOALS),clean)
all: $(BOOT_OUTPUT) $(KERNEL_OUTPUT)
else ifeq ($(wildcard $(BEARSSL_DIR)/inc/bearssl.h),)
all:
	@$(MKDIR) $(BEARSSL_DIR) $(BUILD_DIR)
	@if command -v curl >/dev/null 2>&1; then curl --fail --location --retry 3 --output $(BUILD_DIR)/bearssl.tar.gz https://codeload.github.com/PetitLinux/BearSSL/tar.gz/$(BEARSSL_COMMIT); elif command -v wget >/dev/null 2>&1; then wget --tries=3 --output-document=$(BUILD_DIR)/bearssl.tar.gz https://codeload.github.com/PetitLinux/BearSSL/tar.gz/$(BEARSSL_COMMIT); else echo "curl or wget is required to download BearSSL"; exit 1; fi
	@tar -xzf $(BUILD_DIR)/bearssl.tar.gz --strip-components=1 -C $(BEARSSL_DIR)
	@rm -f $(BUILD_DIR)/bearssl.tar.gz
	@$(MAKE) all
else
all: $(BOOT_OUTPUT) $(KERNEL_OUTPUT)
endif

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

$(BUILD_DIR)/kernel.obj: $(KERNEL_DIR)/main.c $(KERNEL_DIR)/process.h $(KERNEL_DIR)/password.h $(KERNEL_DIR)/boot_info.h $(KERNEL_DIR)/memory.h $(KERNEL_DIR)/framebuffer.h $(KERNEL_DIR)/keyboard.h $(KERNEL_DIR)/mouse.h $(KERNEL_DIR)/fs.h $(KERNEL_DIR)/ide_disk.h $(KERNEL_DIR)/pcnet.h $(KERNEL_DIR)/network.h $(KERNEL_DIR)/web.h $(KERNEL_DIR)/github_logs.h $(KERNEL_DIR)/interrupts.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $< -o $@

$(BUILD_DIR)/camera.obj: $(KERNEL_DIR)/camera.c $(KERNEL_DIR)/camera.h $(KERNEL_DIR)/fs.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/usb_ohci.obj: $(KERNEL_DIR)/usb_ohci.c $(KERNEL_DIR)/usb_ohci.h $(KERNEL_DIR)/memory.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/vems.obj: $(KERNEL_DIR)/vems.c $(KERNEL_DIR)/vems.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/vault.obj: $(KERNEL_DIR)/vault.c $(KERNEL_DIR)/vault.h $(KERNEL_DIR)/password.h $(BEARSSL_DIR)/inc/bearssl.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -O2 $(BEARSSL_CFLAGS) -I$(KERNEL_DIR) -I$(KERNEL_DIR)/freestanding -I$(BEARSSL_DIR)/inc $< -o $@

$(BUILD_DIR)/update.obj: $(KERNEL_DIR)/update.c $(KERNEL_DIR)/update.h $(BEARSSL_DIR)/inc/bearssl.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -O2 $(BEARSSL_CFLAGS) -I$(KERNEL_DIR) -I$(KERNEL_DIR)/freestanding -I$(BEARSSL_DIR)/inc $< -o $@

$(BUILD_DIR)/hda.obj: $(KERNEL_DIR)/hda.c $(KERNEL_DIR)/hda.h $(KERNEL_DIR)/memory.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/audio.obj: $(KERNEL_DIR)/audio.c $(KERNEL_DIR)/audio.h $(KERNEL_DIR)/memory.h $(KERNEL_DIR)/fs.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/process.obj: $(KERNEL_DIR)/process.c $(KERNEL_DIR)/process.h $(KERNEL_DIR)/process_internal.h $(KERNEL_DIR)/memory.h $(KERNEL_DIR)/interrupts.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -mgeneral-regs-only -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/process_entry.obj: $(KERNEL_DIR)/process_entry.S | $(BUILD_DIR)
	$(CC) $(CFLAGS) $< -o $@

$(BUILD_DIR)/web_worker.obj: $(KERNEL_DIR)/web_worker.c $(KERNEL_DIR)/web_worker.h $(KERNEL_DIR)/web.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/web_switch.obj: $(KERNEL_DIR)/web_switch.S | $(BUILD_DIR)
	$(CC) $(CFLAGS) $< -o $@

$(BUILD_DIR)/usb_uvc.obj: $(KERNEL_DIR)/usb_uvc.c $(KERNEL_DIR)/usb_uvc.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/xhci.obj: $(KERNEL_DIR)/xhci.c $(KERNEL_DIR)/xhci.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/update_stage.obj: $(KERNEL_DIR)/update_stage.c $(KERNEL_DIR)/update_stage.h $(KERNEL_DIR)/update_boot.h $(KERNEL_DIR)/update_key.h $(KERNEL_DIR)/update.h $(KERNEL_DIR)/boot_info.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/update_boot.obj: $(KERNEL_DIR)/update_boot.c $(KERNEL_DIR)/update_boot.h $(KERNEL_DIR)/update.h $(KERNEL_DIR)/update_key.h $(KERNEL_DIR)/fs.h $(KERNEL_DIR)/ide_disk.h $(KERNEL_DIR)/boot_info.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/update_client.obj: $(KERNEL_DIR)/update_client.c $(KERNEL_DIR)/update_client.h $(KERNEL_DIR)/update_stage.h $(KERNEL_DIR)/update.h $(KERNEL_DIR)/web.h $(KERNEL_DIR)/memory.h $(KERNEL_DIR)/fs.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/interrupts.obj: $(KERNEL_DIR)/interrupts.c $(KERNEL_DIR)/interrupts.h $(KERNEL_DIR)/framebuffer.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -mgeneral-regs-only -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/memory.obj: $(KERNEL_DIR)/memory.c $(KERNEL_DIR)/memory.h $(KERNEL_DIR)/boot_info.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/memory_utils.obj: $(KERNEL_DIR)/memory_utils.c $(KERNEL_DIR)/memory_utils.h $(KERNEL_DIR)/boot_info.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/ide_disk.obj: $(KERNEL_DIR)/ide_disk.c $(KERNEL_DIR)/ide_disk.h $(KERNEL_DIR)/boot_info.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/partition.obj: $(KERNEL_DIR)/partition.c $(KERNEL_DIR)/partition.h $(KERNEL_DIR)/ide_disk.h $(KERNEL_DIR)/boot_info.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/pcnet.obj: $(KERNEL_DIR)/pcnet.c $(KERNEL_DIR)/pcnet.h $(KERNEL_DIR)/boot_info.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/network.obj: $(KERNEL_DIR)/network.c $(KERNEL_DIR)/network.h $(KERNEL_DIR)/pcnet.h $(KERNEL_DIR)/interrupts.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@


$(BUILD_DIR)/bearssl/%.obj: $(BEARSSL_DIR)/src/%.c $(KERNEL_DIR)/freestanding/string.h
	$(MKDIR) $(dir $@)
	$(CC) $(CFLAGS) -O2 $(BEARSSL_CFLAGS) -I$(KERNEL_DIR)/freestanding -I$(BEARSSL_DIR)/inc -I$(BEARSSL_DIR)/src $< -o $@

$(BUILD_DIR)/password.obj: $(KERNEL_DIR)/password.c $(KERNEL_DIR)/password.h $(KERNEL_DIR)/boot_info.h $(BEARSSL_DIR)/inc/bearssl.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -O2 $(BEARSSL_CFLAGS) -I$(KERNEL_DIR) -I$(KERNEL_DIR)/freestanding -I$(BEARSSL_DIR)/inc $< -o $@

$(BUILD_DIR)/ca_roots.obj: $(KERNEL_DIR)/ca_roots.c $(KERNEL_DIR)/freestanding/string.h $(BEARSSL_DIR)/inc/bearssl.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(BEARSSL_CFLAGS) -I$(KERNEL_DIR)/freestanding -I$(BEARSSL_DIR)/inc $< -o $@

$(BUILD_DIR)/tls.obj: $(KERNEL_DIR)/tls.c $(KERNEL_DIR)/tls.h $(KERNEL_DIR)/network.h $(KERNEL_DIR)/freestanding/string.h $(BEARSSL_DIR)/inc/bearssl.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(BEARSSL_CFLAGS) -I$(KERNEL_DIR) -I$(KERNEL_DIR)/freestanding -I$(BEARSSL_DIR)/inc $< -o $@


$(BUILD_DIR)/web.obj: $(KERNEL_DIR)/web.c $(KERNEL_DIR)/web.h $(KERNEL_DIR)/tls.h $(KERNEL_DIR)/network.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/github_logs.obj: $(KERNEL_DIR)/github_logs.c $(KERNEL_DIR)/github_logs.h $(KERNEL_DIR)/tls.h $(KERNEL_DIR)/network.h $(KERNEL_DIR)/fs.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/framebuffer.obj: $(KERNEL_DIR)/framebuffer.c $(KERNEL_DIR)/framebuffer.h $(KERNEL_DIR)/boot_info.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -mgeneral-regs-only -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/keyboard.obj: $(KERNEL_DIR)/keyboard.c $(KERNEL_DIR)/keyboard.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/mouse.obj: $(KERNEL_DIR)/mouse.c $(KERNEL_DIR)/mouse.h $(KERNEL_DIR)/boot_info.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/fs.obj: $(KERNEL_DIR)/fs.c $(KERNEL_DIR)/fs.h $(KERNEL_DIR)/boot_info.h $(KERNEL_DIR)/ide_disk.h $(KERNEL_DIR)/partition.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BUILD_DIR)/kernel_entry.obj: $(KERNEL_DIR)/efi_entry.c $(KERNEL_DIR)/update_boot.h $(KERNEL_DIR)/update.h $(KERNEL_DIR)/password.h $(KERNEL_DIR)/boot_info.h $(SOURCE_DIR)/gop.h $(SOURCE_DIR)/console.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR) $< -o $@

$(BOOT_OUTPUT): $(BOOT_OBJECTS) | $(EFI_DIR)
	$(LD) $(LDFLAGS) -entry:efi_main -out:$@ $(BOOT_OBJECTS)

$(KERNEL_OUTPUT): $(KERNEL_OBJECTS) | $(KERNEL_EFI_DIR)
	$(LD) $(LDFLAGS) -entry:efi_main -out:$@ $(KERNEL_OBJECTS)

test: | $(BUILD_DIR)
	$(CC) -std=c11 -Wall -Wextra -I$(KERNEL_DIR) tests/storage_partition_test.c $(KERNEL_DIR)/partition.c $(KERNEL_DIR)/fs.c -o $(BUILD_DIR)/storage_partition_test
	$(BUILD_DIR)/storage_partition_test
	$(CC) -std=c11 -Wall -Wextra -I$(KERNEL_DIR) tests/camera_test.c $(KERNEL_DIR)/camera.c -o $(BUILD_DIR)/camera_test
	$(BUILD_DIR)/camera_test
	$(CC) -std=c11 -Wall -Wextra -I$(KERNEL_DIR) tests/usb_uvc_test.c $(KERNEL_DIR)/usb_uvc.c -o $(BUILD_DIR)/usb_uvc_test
	$(BUILD_DIR)/usb_uvc_test

iso: all
	@command -v dd >/dev/null 2>&1 || { echo "Missing ISO tool: dd"; exit 1; }
	@command -v mkfs.fat >/dev/null 2>&1 || { echo "Missing ISO tool: mkfs.fat"; exit 1; }
	@command -v mmd >/dev/null 2>&1 || { echo "Missing ISO tool: mmd"; exit 1; }
	@command -v mcopy >/dev/null 2>&1 || { echo "Missing ISO tool: mcopy"; exit 1; }
	@command -v xorriso >/dev/null 2>&1 || { echo "Missing ISO tool: xorriso"; exit 1; }
	@mkdir -p $(ISO_ROOT)/boot $(ISO_ROOT)/EFI/BOOT $(ISO_ROOT)/EFI/VALLYOS
	@dd if=/dev/zero of=$(EFI_BOOT_IMAGE) bs=1M count=16 status=none
	@mkfs.fat -F 16 $(EFI_BOOT_IMAGE)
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
