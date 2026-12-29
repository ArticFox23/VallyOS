# Processes, storage and audio

## Executables

VEX1 files contain six little-endian 32-bit fields followed by code and initial data. The fields are magic 0x31584556, version 1, code size, data size, entry offset and requested capabilities. Code and data each fit one 4 KiB page. Code is read-only and executable, data and stack are writable and non-executable. Code must be position independent and uses the fixed user virtual addresses 0x400000000000 (code) and 0x400000001000 (data). The stack occupies four pages starting at 0x400000003000.

Use `python3 tools/mkvex.py program.bin PROGRAM.VEX` to package raw code. An exit-only example is the byte sequence `b8 01 00 00 00 cd 80 0f 0b`. Copy the resulting file into VOFS with a supported provisioning path before opening it in File Explorer. The current UI does not import files from USB or host folders.

System calls use interrupt 0x80 with RAX as the number. 0 yields, 1 exits, 3 sleeps for RDX milliseconds, 4 sends RDX to process RSI, 5 receives into RDX with RAX indicating success, and 6 waits for an event. IPC requires a capability grant. Explorer launches external images without IPC grants. The built-in demonstration receives IPC permission. There are four slots, two reserved for the demonstration. Notepad uses a private user-mode process in one of the remaining slots. Its file access is handled by the kernel UI. This is a minimal process ABI, without a general filesystem syscall or dynamic linking.

## VOFS2

A GPT Vally data partition can migrate from VOFS1 after checking that the new metadata area is blank. The original data remains in place. VOFS2 stores binary files in contiguous extents, up to 256 MiB per file subject to available disk space. Two checksummed metadata banks permit recovery from an interrupted metadata update. One previous file version is retained. The trash retains the original directory and supports restoration when the name is free. Deleting from trash permanently removes the entry. Nonempty directories cannot be deleted. Directory names are globally unique in this version. The legacy RAM-only fallback remains limited to VOFS1 sizes.

Explorer supports Ctrl+C, Ctrl+X and Ctrl+V, right-click actions, and dragging a file onto a folder in the current window. T opens the trash. Text files open in Notepad without closing Explorer. The text editor accepts up to 4031 bytes. Binary storage does not yet include image or video viewers or a host file import mechanism.

## Audio

The AC'97 driver supports 48 kHz stereo 16-bit PCM WAV files, with recording up to five seconds. Open a WAV in Explorer, then use P to play, R to record, X to stop and S to save a recording to DOCUMENTS/RECORD.WAV. Saving replaces an existing file of that name. Hardware support requires an Intel ICH AC'97 compatible controller. VirtualBox can expose an AC'97 controller. Other codecs and audio controllers are not supported.

## Checks

Run `make test` for the hosted GPT and VOFS recovery tests and `make all` for the EFI binaries. In a VM, check window restore, opening text while keeping Explorer open, file copy and move, trash and version restore, and the audio device with an AC'97 controller. The hosted tests do not exercise DMA or the user-mode CPU transition.
