; =============================================================================
; Project : Vally OS
; File    : start.asm
; Module  : Vally Boot Manager
; Author  : Vally Project
; Version : 0.0.1 Seed
; License : MIT
; =============================================================================

BITS 64

section .text
global _start

_start:

    ; Il codice arriverà qui nelle prossime versioni.

.loop:
    jmp .loop

; Riservato al futuro percorso di avvio legacy BIOS.
; VallyOS usa UEFI come percorso principale.