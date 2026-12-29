# Stato rispetto al dossier tecnico VallyOS

Riferimento di progetto: Vally_OS_Dossier_Tecnico.pdf, sezioni 2–9. Questa è una verifica incrementale del ramo di sviluppo. Le funzioni sperimentali non equivalgono a conformità completa.

| Area | Stato | Evidenza e lavoro restante |
|---|---|---|
| Costituzione | Parziale | Accesso locale, impostazioni e controllo degli invii manuali. Mancano isolamento completo dei servizi, permessi, aggiornamenti controllati e una valutazione di sicurezza indipendente. |
| Core ibrido x86-64/UEFI | Parziale | Boot EFI e kernel separati. `kernel/process.c` e `process_entry.S` introducono spazi virtuali separati, ring 3, preemption da timer, syscall limitate e messaggi a una posizione. Solo due programmi dimostrativi incorporati. Driver e UI restano nel kernel. Servono caricamento eseguibili, gestione completa delle risorse e IPC generalizzato. |
| Memoria | Parziale | Allocatore di pagine e mapping separati per codice, dati e stack dei worker. Pagine codice in sola lettura, dati e stack non eseguibili; pagina di guardia. Manca memoria virtuale generale, allocazione dinamica per processo e politica adattiva. |
| VGS | Parziale | Desktop singolo, finestre, snap, temi e animazioni leggere. Corretto il ripristino dopo massimizzazione tramite snap o resize. Mancano framework separato, compositing completo e adattamento misurato all'hardware. |
| VOFS | Parziale | File e directory su RAM o volume compatibile, controllo limiti GPT. Mancano cronologia, cestino, cifratura dati, compressione adattiva, journal e lettura FAT32/exFAT/NTFS. |
| VEMS | Iniziale | Profili che cambiano la frequenza del timer. Mancano misure energetiche reali, controllo CPU, batteria e ibernazione. |
| VUS | Non implementato | Servono manifest firmati, staging, verifica, consenso, slot di ripristino e rollback automatico. |
| Boot Manager / VKI | Parziale | Avvio UEFI di due immagini EFI. Mancano formato VKI firmato, verifica obbligatoria e modalità recupero/diagnostica complete. |
| Servizi e driver | Parziale | PCnet, DHCP, DNS, TCP e TLS prototipali. Browser testuale sincrono. Wi-Fi, audio e isolamento dei driver restano da realizzare. |
| Assistente | Non implementato | Previsto opzionale e sotto controllo dell'utente. |

## Prossime priorità

1. Consolidare la separazione dei processi con caricamento di programmi, validazione degli argomenti delle syscall, limiti di risorse e test di fault.
2. Separare servizi UI e applicazioni dal kernel tramite IPC; mantenere i driver critici nel nucleo.
3. Rendere VOFS recuperabile dopo interruzioni e progettare la cifratura dei dati personali con gestione delle chiavi.
4. Implementare verifica VKI e aggiornamenti atomici VUS con rollback.
5. Misurare consumi e prestazioni prima di estendere VEMS e gli effetti grafici.

## Dimostrazione processi

In Impostazioni → Gestione attività → Processi, avviare la demo. Due worker condividono gli indirizzi virtuali ma usano pagine fisiche distinte. Il primo invia messaggi al secondo. Il secondo tenta infine una scrittura nella propria pagina di codice e viene terminato per fault. È una prova limitata di isolamento, non un ambiente per eseguire programmi arbitrari.

La demo richiede paging a quattro livelli e supporto NX. Il kernel usa FXSAVE per lo stato x87/SSE, con estensioni non salvate disabilitate. Il test QEMU in CI verifica avvio, scambio IPC, uscita e fault di scrittura. Non sostituisce una verifica di sicurezza o di hardware fisico.
