# VallyOS

VallyOS is an experimental x86-64 UEFI operating system project.

The boot manager reads `EFI/VALLYOS/KERNEL.EFI` from the EFI System Partition and starts it as a separate UEFI image. The kernel locates the graphics framebuffer, obtains the UEFI memory map, exits boot services, and draws the VallyOS logo.

The kernel is currently a UEFI application, which is a stepping stone toward a native kernel. It reads UEFI memory descriptors and has a minimal page allocator for conventional RAM; memory freeing and hardware drivers are not implemented yet.

## Build

The Makefile expects Clang, `lld-link`, GNU Make, and a Unix-compatible shell for `mkdir -p` and `rm -rf`. Run `make` from the repository root. It creates:

- `build/EFI/BOOT/BOOTX64.EFI`
- `build/EFI/VALLYOS/KERNEL.EFI`

Copy both files to those paths on a FAT-formatted EFI System Partition or virtual disk, then start with UEFI enabled.
