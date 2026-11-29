# VallyOS

**A from-scratch x86-64 operating system experiment, built in the Principality of Eisverna.**

VallyOS boots through UEFI and starts its own kernel. The project is exploring the first steps of a usable operating system: a graphical sign-in, a small desktop, settings, and system information. It is an early prototype, not a Linux distribution or a finished daily-use OS.

## What you can try

- On first boot, create one local user. The next boot shows its sign-in screen.
- After signing in, open the desktop cards for **Settings**, **System Information**, and **About VallyOS**. Appearance is inside Settings.
- Preview and save one of four color themes.
- See kernel uptime, available memory pages, and whether the firmware exposes its TPM 2 interface.
- Read the startup time from kernel timer initialization to the first setup or sign-in screen.

## Controls

- **First boot:** Tab moves between fields; Enter advances or saves.
- **Sign-in/setup:** F2 opens Settings.
- **Desktop:** Up/Down selects a card; Enter opens it; Escape signs out.
- **Settings:** Enter opens Appearance; Escape returns.
- **Appearance:** Left/Right previews themes; Enter saves; Escape returns to Settings.

The current interface uses a PS/2 keyboard. Mouse and native USB keyboard support are not implemented.

## Build

The build needs Clang, `lld-link`, GNU Make, and a Unix-compatible shell.

```sh
make
```

The build creates:

- `build/EFI/BOOT/BOOTX64.EFI`
- `build/EFI/VALLYOS/KERNEL.EFI`

Copy these files to the matching paths on a FAT-formatted EFI System Partition, then boot with UEFI enabled. A virtual machine is the safest place to try this early kernel.

## Project status and safety

VallyOS is an educational prototype. It does not yet have a filesystem, desktop applications, networking, paging, or memory protection. The saved password check is a small non-cryptographic fingerprint, not secure password storage. Use only a throwaway test password.

## Italiano

VallyOS è un sistema operativo x86-64 sperimentale, costruito da zero nel Principato di Eisverna. Si avvia tramite UEFI, esegue un proprio kernel e sta costruendo le prime schermate utilizzabili: registrazione, accesso, desktop, impostazioni e informazioni di sistema. È un prototipo didattico, non un sistema pronto per l'uso quotidiano.
