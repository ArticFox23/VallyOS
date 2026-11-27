# VallyOS

VallyOS is an experimental x86-64 UEFI operating system project.

The development branch contains a UEFI boot menu and an early framebuffer kernel preview. Selecting **Start VallyOS** locates the UEFI Graphics Output Protocol, builds a versioned boot information structure, and calls `kernel_main`, which draws a VallyOS logo directly to the framebuffer.

This preview is linked into the boot manager EFI application. It is not yet a separately loaded kernel and still runs before `ExitBootServices`; the memory map handoff is reserved for the next loader stage.

## Build

The Makefile expects Clang, `lld-link`, GNU Make, and a Unix-compatible shell for `mkdir -p` and `rm -rf`. Run `make` from the repository root. The EFI application is written to `build/EFI/BOOT/BOOTX64.EFI`.

Copy `BOOTX64.EFI` to `EFI/BOOT/BOOTX64.EFI` on a FAT-formatted EFI System Partition or virtual disk, then start with UEFI enabled.
