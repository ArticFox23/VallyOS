# VallyOS

VallyOS is an experimental x86-64 UEFI operating system project.

The development branch contains a UEFI boot menu and an early framebuffer kernel preview. Selecting **Start VallyOS** locates the UEFI Graphics Output Protocol, obtains the memory map, exits UEFI boot services, and calls `kernel_main`. The kernel draws a VallyOS logo directly to the framebuffer.

The kernel entry code is linked into the boot manager EFI application for this first handoff milestone. Loading a separate kernel image and adding memory management remain future work.

## Build

The Makefile expects Clang, `lld-link`, GNU Make, and a Unix-compatible shell for `mkdir -p` and `rm -rf`. Run `make` from the repository root. The EFI application is written to `build/EFI/BOOT/BOOTX64.EFI`.

Copy `BOOTX64.EFI` to `EFI/BOOT/BOOTX64.EFI` on a FAT-formatted EFI System Partition or virtual disk, then start with UEFI enabled.
