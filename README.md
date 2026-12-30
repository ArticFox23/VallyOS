# VallyOS

> Experimental UEFI operating system. Back up virtual disks and test in a virtual machine.

## Download

The newest stable ISO is published at [GitHub Releases](https://github.com/ArticFox23/VallyOS/releases/latest). Open [all VallyOS releases](https://github.com/ArticFox23/VallyOS/releases) to choose a Beta or Insider prerelease. Each release includes a downloadable `VallyOS.iso`; check the release name and commit before installing.

VallyOS does not yet install OS updates in place. For now, download the newer ISO and boot/install it manually. An in-OS updater is being developed around signed VUS packages and A/B boot validation; it must stay disabled until a production public key and the ESP update path are provisioned.


VallyOS is an experimental x86-64 UEFI operating system project.

The boot manager reads `EFI/VALLYOS/KERNEL.EFI` from the EFI System Partition and starts it as a separate UEFI image. The kernel locates the graphics framebuffer, obtains the UEFI memory map, exits boot services, and draws the VallyOS logo.

The kernel reads UEFI memory descriptors and has a minimal page allocator for conventional RAM. System Information reports whether the firmware exposes the UEFI TCG2 (TPM 2) protocol; this is a read-only interface check, not a BIOS configuration control. Its framebuffer main screen shows the VallyOS logo, kernel status, and free page count, with Appearance and System Information menu pages. Up/Down navigate the main menu. Theme changes are confined to Appearance: Left/Right preview four themes, including High contrast, Enter saves the choice for the boot manager and kernel, and Escape discards the preview and returns. System Information displays the current theme without changing it. Input currently uses a minimal polling PS/2 keyboard driver; native USB keyboard support, paging, and memory protection are not implemented yet. The kernel also has reusable framebuffer drawing primitives, a visual panic screen, and allocation/release for individual or contiguous 4 KiB pages.

## Build

The Makefile expects Clang, `lld-link`, GNU Make, and a Unix-compatible shell for `mkdir -p` and `rm -rf`. Run `make` from the repository root. It creates:

- `build/EFI/BOOT/BOOTX64.EFI`
- `build/EFI/VALLYOS/KERNEL.EFI`

Copy both files to those paths on a FAT-formatted EFI System Partition or virtual disk, then start with UEFI enabled.
