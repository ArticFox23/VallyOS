# VallyOS

VallyOS is an experimental x86-64 UEFI operating system project.

The boot manager reads `EFI/VALLYOS/KERNEL.EFI` from the EFI System Partition and starts it as a separate UEFI image. The kernel locates the graphics framebuffer, obtains the UEFI memory map, exits boot services, and shows account setup on first boot or a sign-in page on later boots. Successful sign-in opens the kernel menu.

The kernel reads UEFI memory descriptors and has a minimal page allocator for conventional RAM. It installs an IDT for the 32 CPU exception vectors and displays the vector and error code on a fatal exception. A 100 Hz legacy PIT timer is delivered through the remapped 8259 PIC; only IRQ0 is unmasked. The System Information page shows uptime, and the idle loop uses `hlt` between timer ticks. APIC support and other hardware IRQs are not implemented yet. System Information reports whether the firmware exposes the UEFI TCG2 (TPM 2) protocol; this is a read-only interface check, not a BIOS configuration control. After sign-in, the framebuffer main menu shows the VallyOS logo, kernel status, and free page count, with Appearance and System Information pages. Up/Down navigate the main menu. Theme changes are confined to Appearance: Left/Right preview four themes, including High contrast, Enter saves the choice for the boot manager and kernel, and Escape discards the preview and returns. System Information displays the current theme without changing it. Input currently uses a minimal polling PS/2 keyboard driver; native USB keyboard support, paging, and memory protection are not implemented yet. The kernel also has reusable framebuffer drawing primitives, a visual panic screen, and allocation/release for individual or contiguous 4 KiB pages.

## Build

The Makefile expects Clang, `lld-link`, GNU Make, and a Unix-compatible shell for `mkdir -p` and `rm -rf`. Run `make` from the repository root. It creates:

- `build/EFI/BOOT/BOOTX64.EFI`
- `build/EFI/VALLYOS/KERNEL.EFI`

Copy both files to those paths on a FAT-formatted EFI System Partition or virtual disk, then start with UEFI enabled.


## First interactive screen

The boot manager starts the kernel directly. On the first boot, VallyOS asks for a username and password, then saves the account record in UEFI non-volatile variables. Later boots show the login screen and check the password against the saved record. Passwords are masked while typing.

This is an early prototype, not secure account protection: the stored password check is a small non-cryptographic fingerprint, and the kernel has no memory protection. Use a throwaway password only. A secure login needs a cryptographic password KDF and protected storage.

Press F2 at the setup or login screen to open the existing system options. The current PS/2 keyboard driver has no mouse support, so the shortcut is keyboard-only. The options currently contain Appearance and System Information.

The displayed startup duration measures from kernel timer initialization to the first login or setup screen. It does not include firmware startup or the time from pressing the computer's power button.
