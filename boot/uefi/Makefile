# =============================================================================
# Vally OS - UEFI Boot Manager
# Versione 0.0.1 Seed
# =============================================================================

CC = clang

EFI_PATH = /usr

BUILD = ../../build

CFLAGS = \
	-fpic \
	-fshort-wchar \
	-mno-red-zone \
	-ffreestanding \
	-I$(EFI_PATH)/include/efi \
	-I$(EFI_PATH)/include/efi/x86_64

LDFLAGS = \
	-nostdlib \
	-L$(EFI_PATH)/lib \
	-lefi


SOURCES = \
	boot.c \
	console.c


all: $(BUILD)/BOOTX64.EFI


$(BUILD)/BOOTX64.EFI: $(SOURCES)
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(SOURCES) -o $(BUILD)/BOOTX64.EFI $(LDFLAGS)


clean:
	rm -rf $(BUILD)