# Stato rispetto al dossier tecnico VallyOS

Verifica incrementale del ramo Dev-version. Le funzioni elencate come parziali richiedono ulteriore lavoro e verifica su hardware.

| Area | Stato | Implementato e lavoro restante |
|---|---|---|
| Costituzione | Parziale | Accesso locale e impostazioni. Servono permessi per servizi e applicazioni, gestione delle chiavi e revisione indipendente della sicurezza. |
| Core ibrido x86-64/UEFI | Parziale | Processi ring 3, preemption, VEX1, IPC con capacità e Blocco note isolato. Restano syscall generali, servizi separati e limiti dinamici. |
| Memoria | Parziale | Allocatore di pagine, mapping per processo e protezione NX. Restano memoria virtuale generale e allocazione dinamica per processo. |
| VGS | Parziale | Finestre, temi, menu contestuali personalizzabili e accesso ai file dal desktop. Restano compositing completo, accessibilità e misure di fluidità. |
| VOFS | Parziale | VOFS2 con dati binari, metadati con checksum, cestino e una versione precedente. Restano cifratura, compressione e lettura FAT32/exFAT/NTFS. |
| VEMS | Iniziale | Profili della frequenza del timer. Restano misure energetiche, gestione CPU, batteria e ibernazione. |
| VUS | Non implementato | Servono manifest firmati, staging, verifica e rollback. |
| Boot Manager / VKI | Parziale | Avvio UEFI di immagini EFI. Restano formato VKI firmato e recupero verificato. |
| Servizi e driver | Parziale | PCnet, rete prototipale, AC'97 e HD Audio sperimentale. Fotocamera con assemblatore UVC YUY2 e salvataggio BMP, senza trasporto USB host. Restano USB/xHCI, Wi-Fi, isolamento dei driver e robustezza di rete. |
| Assistente | Non implementato | Previsto opzionale e sotto controllo dell'utente. |

## Priorità

1. Verificare audio in VirtualBox con controller e input/output abilitati, aggiungendo diagnostica per codec e dispositivi.
2. Implementare USB host e collegare il trasporto UVC all'assemblatore YUY2.
3. Estendere syscall, permessi e IPC per spostare servizi fuori dal kernel.
4. Progettare cifratura VOFS e gestione delle chiavi, poi aggiornamenti firmati VUS e rollback VKI.
5. Misurare latenza grafica, memoria e consumi prima di estendere VEMS e VGS.

## Verifiche

La CI esegue test ospitati VOFS e fotocamera e prove QEMU di processi e audio emulato. La prova della fotocamera usa pacchetti sintetici, senza dispositivo USB. Il dispositivo audio fisico e la configurazione dell'host richiedono verifiche dedicate.
