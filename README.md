# VallyOS

**A from-scratch x86-64 operating system experiment, built in the Principality of Eisverna.**

VallyOS boots through UEFI and starts its own kernel. The project is exploring the first steps of a usable operating system: a graphical sign-in, a small desktop, settings, and system information. It is an early prototype, not a Linux distribution or a finished daily-use OS.

## What you can try

- On first boot, create one local user. The next boot shows its sign-in screen.
- After signing in, open desktop cards for **Settings**, **Task Manager**, **System Information**, and **About VallyOS**. Appearance and language selection are inside Settings.
- Preview and save one of four color themes, and choose English or Italian in Settings.
- See estimated CPU load, usable/free/used RAM, uptime, and whether the firmware exposes its TPM 2 interface.
- Read the startup time from kernel timer initialization to the first setup or sign-in screen.

## Controls

- **First boot:** Tab moves between fields; Enter advances or saves.
- **Sign-in/setup:** F2 opens Settings.
- **Desktop:** Move and click the PS/2 mouse, or use Up/Down and Enter; Escape signs out.
- **Settings:** Up/Down selects Appearance or Language; Enter opens Appearance or switches the saved language; Escape returns.
- **Appearance:** Left/Right previews themes; Enter saves; Escape returns to Settings.

The current interface supports a PS/2 keyboard and a polled PS/2 mouse. Mouse input depends on the machine or emulator exposing a standard PS/2 controller. Native USB input is not implemented. The Task Manager CPU percentage is an estimate from idle timer ticks.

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

VallyOS è un sistema operativo x86-64 sperimentale, costruito da zero nel Principato di Eisverna. Si avvia tramite UEFI, esegue un proprio kernel e sta costruendo le prime schermate utilizzabili: registrazione, accesso, desktop, impostazioni e informazioni di sistema. Dopo l'accesso, il desktop include il Task Manager con carico CPU stimato, memoria disponibile e tempo di attivita. Il mouse PS/2 permette di aprire le schede; da Impostazioni si possono scegliere Aspetto e lingua inglese o italiana. È un prototipo didattico, non un sistema pronto per l'uso quotidiano.
