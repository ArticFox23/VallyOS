# =============================================================================
# Vally OS Build System
# Version 0.0.1 "Seed"
# =============================================================================

ASM      = nasm
BUILD    = build
BOOT     = boot/uefi

all: $(BUILD)/start.bin

$(BUILD)/start.bin: $(BOOT)/start.asm
	mkdir -p $(BUILD)
	$(ASM) -f bin $(BOOT)/start.asm -o $(BUILD)/start.bin

clean:
	rm -rf $(BUILD)