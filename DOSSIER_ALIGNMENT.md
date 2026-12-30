# Stato rispetto al dossier tecnico VallyOS

Verifica incrementale del ramo Dev-version. Le funzioni elencate come parziali richiedono ulteriore lavoro e verifica su hardware.

| Area | Stato | Implementato e lavoro restante |
|---|---|---|
| Costituzione | Parziale | Accesso locale e impostazioni. Servono permessi per servizi e applicazioni, gestione delle chiavi e revisione indipendente della sicurezza. |
| Core ibrido x86-64/UEFI | Parziale | Processi ring 3, preemption, VEX1, IPC con permessi per destinatario e registro servizi. Restano syscall generali, servizi separati e limiti dinamici. |
| Memoria | Parziale | Allocatore di pagine, mapping per processo e protezione NX. Restano memoria virtuale generale e allocazione dinamica per processo. |
| VGS | Parziale | Finestre, temi, menu contestuali per titolo e barra applicazioni, movimento ridotto e confronto dei pixel presentati. I menu consentono di configurare le azioni per browser e dispositivi multimediali. Restano compositing completo e ulteriori funzioni di accessibilità. |
| VOFS | Parziale | VOFS2 con dati binari, cestino, versioni e copie cifrate VLT1 su richiesta. Restano cifratura del volume, compressione e lettura FAT32/exFAT/NTFS. |
| VEMS | Parziale | Profili del timer con riduzione durante inattività. Restano misure energetiche, gestione CPU, batteria e ibernazione. |
| VUS | Parziale | Verifica di manifest ECDSA P-256 e SHA-256 e staging locale di candidati. La chiave pubblica è ancora da configurare. Restano antirollback e installazione sicura al boot. |
| Boot Manager / VKI | Parziale | Avvio UEFI e macchina a stati per prova e ritorno allo slot confermato. Restano persistenza protetta e integrazione nel boot manager. |
| Servizi e driver | Parziale | PCnet, rete, AC'97, HD Audio e OHCI con enumerazione delle porte root. Inventario xHCI in sola lettura e analisi dei descrittori UVC. Editor e calcolatrice usano processi ring 3. Restano streaming UVC, trasferimenti xHCI, hub, EHCI, Wi-Fi e isolamento dei driver. |
| Assistente | Non implementato | Previsto opzionale e sotto controllo dell'utente. |

## Priorità

1. Verificare ingresso e uscita audio in VirtualBox.
2. Completare trasferimenti periodici USB, UVC e xHCI.
3. Spostare servizi di rete e archiviazione nei processi isolati.
4. Integrare VUS e VKI nel boot manager con chiavi di produzione e stato protetto.
5. Misurare latenza grafica, memoria e consumi per estendere VEMS e VGS.

Il browser gestisce collegamenti testuali cliccabili, cronologia ed errori di navigazione. Non dispone ancora di JavaScript, CSS o rendering completo delle pagine web.

## Verifiche

La CI esegue test ospitati VOFS e fotocamera e prove QEMU di processi e audio emulato. La prova della fotocamera usa pacchetti sintetici, senza dispositivo USB. Il dispositivo audio fisico e la configurazione dell'host richiedono verifiche dedicate.
