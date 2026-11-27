# VallyOS

VallyOS is an experimental operating system project targeting x86-64 UEFI.

The current code is an early boot manager prototype. It writes a short startup message through the UEFI text console; kernel loading and hardware support are not implemented yet.

## Build

The Makefile expects Clang, `lld-link`, and GNU Make. Run `make` from the repository root. The EFI application is written to `build/EFI/BOOT/BOOTX64.EFI`.

To test it, copy `BOOTX64.EFI` to `EFI/BOOT/BOOTX64.EFI` on a FAT-formatted EFI System Partition or virtual disk, then start the VM with UEFI enabled.
