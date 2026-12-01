# VallyOS

**A from-scratch x86-64 operating system experiment, built in the Principality of Eisverna.**

VallyOS boots through UEFI and starts its own kernel. The project is exploring the first steps of a usable operating system: a graphical sign-in, a small desktop, settings, and system information. It is an early prototype, not a Linux distribution or a finished daily-use OS.

The implementation status against the full technical dossier is tracked in [DOSSIER_ALIGNMENT.md](DOSSIER_ALIGNMENT.md).

## What you can try

- On first boot, create one local user. The next boot shows its sign-in screen.
- The desktop shows **This PC**, **Documents**, **Settings**, and **Task Manager** icons, plus a Start menu on the right and a bottom taskbar with a clock on the left. Start includes Notepad, Task Manager, Settings, This PC, Network, Command Prompt, Media Player, Calendar, and Calculator (short screens show Media Player, Calendar, and Calculator on a second Start page). The filesystem is still in RAM, but the latest note is backed up in UEFI nonvolatile variables, so it survives reboot; it is not stored in the VDI disk.
- Preview and save one of four color themes; choose English or Italian; view and set the firmware date and time; choose a fixed UTC, Rome CET, or New York EST offset; and select a high, medium, or low timer profile.
- The Task Manager refreshes estimated CPU load, CPU model and logical processor count, kernel-managed RAM use, RAM-filesystem bytes read/written, uptime, and the UEFI graphics mode. GPU load and physical disk statistics are labelled unavailable until their device drivers exist. The Network page reports the detected AMD PCnet PCI adapter and DHCP configuration. The prototype includes polled PCnet Ethernet, IPv4, DHCP, DNS, ICMP ping, UDP, a minimal TCP client, BearSSL TLS, and a text-only HTTPS browser. TCP and HTTP are incomplete and may fail with modern servers; Wi-Fi is not implemented. Documents reports that the disk driver is unavailable; note backup uses UEFI NVRAM, not the VDI.
- See the VallyOS startup logo and progress indicator while kernel memory, the RAM filesystem, and input are initialized. The sign-in screen also shows time from kernel initialization.

## Controls

- **First boot:** Tab moves between fields; Enter advances or saves.
- **Sign-in/setup:** F2 opens a limited options page with Appearance, Restart, and Shut Down. Appearance changes the theme; full Settings are available after sign-in.
- **Desktop:** Click icons or Start with a PS/2 mouse; Start is at the right of the taskbar. Apps open in movable windows. Drag a title bar to move it, drag the bottom-right corner to resize, use the minimize, maximize/restore, and close buttons, and click a taskbar tab to restore a minimized app. Up to seven prototype app screens can stay open (four visible and three minimized). New apps open in a cascade without rearranging existing windows. Drag a title bar to a screen edge to snap left or right, or to a corner to snap into a quarter. Click a window or its taskbar tab to focus it. Up/Down and Enter also open desktop icons. Escape signs out.
- **Settings:** Up/Down selects Appearance, Language, Date and Time, Region, or Performance; Enter opens or changes the selected item. The clock editor uses Left/Right to choose a field, Up/Down to adjust it, and Enter to save.
- **Appearance:** Left/Right previews themes; Enter saves; Escape returns to Settings.
- **Calculator:** Type up to nine digits per value; Tab selects the second value; Up/Down changes the operation; Enter calculates. **Calendar** shows the firmware date and time.

The built-in prompt accepts visible keyboard text and supports HELP, WHOAMI, RAM, FILES, VERIFY, DOWNLOAD, NET, DISK, UPTIME, TIME, CLEAR, VER, REBOOT, and OFF. VERIFY prints a non-cryptographic checksum for documents currently readable from RAM. DOWNLOAD and NET use the prototype PCnet network stack. DISK reports storage limitations. Media Player is an app placeholder until an audio driver and playback support exist. The current interface supports a PS/2 keyboard and a polled PS/2 mouse. The window manager supports up to four visible apps and three minimized apps (seven open app screens total). Drag a title bar to a side edge to snap to half the screen or to a corner to snap to a quarter; launching from Start does not automatically tile other windows. These are UI screens rather than scheduled processes, and app data is still shared. On screens shorter than 175 pixels, app content may be clipped. Mouse input depends on the machine or emulator exposing a standard PS/2 controller. Native USB input is not implemented. The CPU percentage is estimated from idle timer ticks. The high/medium/low profile changes the timer rate (100/50/20 Hz), not CPU clock speed. RAM use covers only pages allocated by the kernel page allocator. Filesystem read/write totals are RAM operations and are lost on reboot; physical disk counters require a block-device driver. GPU utilization remains unavailable until its driver exists. TLS uses the pinned BearSSL source revision in the Makefile; crypto and certificate validation are not reimplemented in-house.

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

VallyOS is an educational prototype. The filesystem itself exists only in RAM and is rebuilt at boot. The latest note is backed up in UEFI NVRAM; VallyOS has a basic IDE path and prototype network stack, but no production-ready storage, networking, audio playback, paging, or memory protection. TLS verification requires a correct firmware clock in UTC or a UEFI timezone offset. The saved password check is a small non-cryptographic fingerprint, not secure password storage. Use only a throwaway test password.

## Italiano

VallyOS è un sistema operativo x86-64 sperimentale, costruito da zero nel Principato di Eisverna. Si avvia tramite UEFI e include registrazione, accesso, un desktop con Start e taskbar, impostazioni e informazioni di sistema. Prima dell'accesso F2 mostra solo Aspetto, Riavvia e Spegni; dopo l'accesso sono disponibili le impostazioni complete. Documents mantiene il file system in RAM e conserva l'ultima nota in una variabile UEFI non volatile: la nota sopravvive al riavvio, ma non viene scritta nel VDI. Il Task Manager mostra CPU stimata, memoria, letture/scritture del file system RAM e modalità video GOP. La rete include driver PCnet, DHCP/IPv4, DNS, ping, UDP, un client TCP minimale, TLS BearSSL e un browser HTTPS testuale; il TCP e la gestione HTTP sono ancora incompleti e possono fallire con server moderni. Wi-Fi non è implementato. La navigazione TLS dipende da un orologio firmware corretto, convertito in UTC se UEFI fornisce il fuso; la data passata a BearSSL usa giorni dall’anno 0 come richiesto dalla sua API. La persistenza su disco e la lettura del carico GPU restano limitate. All'avvio viene mostrato il logo VallyOS durante una breve attesa, poi si apre la schermata di accesso. Dopo il login il desktop mostra solo file e cartelle presenti nella directory VOFS `DESKTOP`; le icone di sistema si aprono da Start. Aprendo Start le finestre già aperte restano visibili dietro il menu. Le app si aprono in finestre spostabili e ridimensionabili: trascina la barra del titolo o l'angolo in basso a destra; **M** massimizza/ripristina e **X** chiude. Aprendo app da Start, le finestre esistenti restano nella loro posizione e la nuova si apre in cascata; clicca una finestra o la sua scheda taskbar per attivarla; l’ultima finestra attivata resta sopra le altre. Trascina la barra del titolo verso un bordo laterale per occupare metà schermo o verso un angolo per occupare un quarto. Start include Blocco Note, Gestione attività, Impostazioni, Questo PC, Rete, Prompt, Lettore multimediale, Calendario e Calcolatrice (sugli schermi bassi le ultime app sono nella seconda pagina Start). Puoi tenere aperte fino a sette schermate app: quattro visibili e tre minimizzate. Blocco Note scrive nella RAM e salva una copia dell'ultima nota nella memoria non volatile UEFI, non sul disco virtuale. Il browser accetta URL o parole di ricerca, mostra il testo HTML estratto e permette di spostare il cursore con frecce/Home/Fine; prompt, Blocco Note e campi di accesso/registrazione permettono l'inserimento nel mezzo. Le lettere minuscole hanno glifi distinti; Shift e Caps Lock cambiano il caso e la barra mostra lo stato Caps. Il tasto Windows apre Start; il pulsante LOCK nella barra torna all'accesso senza chiudere le finestre. Durante spostamento e resize il compositore usa un back buffer, con presentazione ancora limitata dal framebuffer GOP. Il lettore multimediale è una schermata segnaposto finché non esiste un driver audio. VallyOS Prompt supporta HELP, WHOAMI, RAM, FILES, VERIFY, DOWNLOAD, NET, DISK, UPTIME, TIME, CLEAR, VER, REBOOT e OFF. VERIFY mostra un checksum non crittografico dei documenti RAM; DOWNLOAD segnala che mancano il driver PCnet e lo stack di rete. La navigazione internet resta parziale: il browser estrae testo e link da HTML ma non esegue CSS o JavaScript; HTTPS richiede l'orologio UEFI corretto e una catena certificati valida. Il Wi-Fi e il salvataggio persistente su disco non sono ancora implementati. È un progetto didattico, non un sistema pronto per l'uso quotidiano.
