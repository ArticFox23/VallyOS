#!/usr/bin/env bash
set -euo pipefail

if [ "$#" -ne 3 ]; then
  echo "usage: $0 OUTPUT.img BOOTX64.EFI KERNEL.EFI" >&2
  exit 2
fi

image=$1
boot=$2
kernel=$3
esp=${image%.img}.esp.img
mkdir -p "$(dirname "$image")"
: "${DISK_SIZE_MIB:=128}"
: "${ESP_SIZE_MIB:=64}"

for tool in dd sgdisk mkfs.fat mmd mcopy; do
  command -v "$tool" >/dev/null 2>&1 || { echo "missing required tool: $tool" >&2; exit 1; }
done
test -s "$boot"
test -s "$kernel"

dd if=/dev/zero of="$image" bs=1M count="$DISK_SIZE_MIB" status=none
sgdisk --clear \
  --new=1:2048:+${ESP_SIZE_MIB}M --typecode=1:EF00 --change-name=1:VALLY_EFI \
  --new=2:0:0 --typecode=2:7c6f4d11-2a56-4f41-9d56-56414c4c5946 \
  --change-name=2:VALLY_DATA "$image"
sgdisk --verify "$image"

dd if=/dev/zero of="$esp" bs=1M count="$ESP_SIZE_MIB" status=none
mkfs.fat -F 32 -n VALLYEFI "$esp"
mmd -i "$esp" ::/EFI
mmd -i "$esp" ::/EFI/BOOT
mmd -i "$esp" ::/EFI/VALLYOS
mcopy -i "$esp" "$boot" ::/EFI/BOOT/BOOTX64.EFI
mcopy -i "$esp" "$kernel" ::/EFI/VALLYOS/KERNEL.EFI

dd if="$esp" of="$image" bs=512 seek=2048 conv=notrunc status=none
rm -f "$esp"
echo "Created GPT disk image: $image"
