# Stato rispetto al dossier tecnico VallyOS

Verifica incrementale dei canali main (Stable), beta e deve (Insider). I tre rami sono allineati sullo stesso albero di codice di base; i build automatici producono una release per canale. Le funzioni parziali richiedono ulteriore verifica, inclusa VirtualBox.

| Area | Stato | Implementato e lavoro restante |
|---|---|---|
| Costituzione | Parziale | Accesso locale e impostazioni. Servono permessi per servizi e applicazioni, gestione delle chiavi e revisione indipendente della sicurezza. |
| Core ibrido x86-64/UEFI | Parziale | Processi ring 3, preemption, VEX1, IPC con permessi per destinatario e registro servizi. Restano syscall generali, servizi separati e limiti dinamici. |
| Memoria | Parziale | Allocatore di pagine, mapping per processo e protezione NX. Restano memoria virtuale generale e allocazione dinamica per processo. |
| VGS | Parziale | Finestre, temi, menu contestuali per titolo e barra applicazioni, movimento ridotto e confronto dei pixel presentati. I menu consentono di configurare le azioni per browser e dispositivi multimediali. Restano compositing completo e ulteriori funzioni di accessibilità. |
| VOFS | Parziale | VOFS2 con dati binari, cestino, versioni e copie cifrate VLT1 su richiesta. Restano cifratura del volume, compressione e lettura FAT32/exFAT/NTFS. |
| Accessibilità e UX | Parziale | Tema ad alto contrasto, inglese/italiano e movimento ridotto. Prossimi passi: testo scalabile, focus sempre visibile, messaggi d'errore comprensibili e flussi coerenti mouse/tastiera, con priorità a scuola e persone anziane. |
| VEMS | Parziale | Profili del timer con riduzione durante inattività. Restano misure energetiche, gestione CPU, batteria e ibernazione. |
| VUS | Parziale | Controllo, download e installazione dal menu Aggiornamenti: manifesto ECDSA P-256 + SHA-256 verificato ad ogni avvio, antirollback, slot A/B su VOFS, avvio di prova con ritorno automatico, test QEMU. Serve la chiave pubblica (`tools/vus_generate_key.sh`). Restano: Secure Boot, niente aggiornamento del supporto di avvio/ISO, nessun canale di recupero manuale, prova su VirtualBox. |
| Boot Manager / VKI | Parziale | Avvio UEFI e macchina a stati per prova e ritorno allo slot confermato. Restano persistenza protetta e integrazione nel boot manager. |
| Servizi e driver | Parziale | PCnet, rete, AC'97, HD Audio e OHCI con enumerazione delle porte root. Inventario xHCI in sola lettura e analisi dei descrittori UVC. Editor e calcolatrice usano processi ring 3. Restano streaming UVC, trasferimenti xHCI, hub, EHCI, Wi-Fi e isolamento dei driver. |
| Assistente | Non implementato | Previsto opzionale e sotto controllo dell'utente. |

## Priorità

1. Rendere più leggibili i flussi principali: testo scalabile, focus evidente, messaggi chiari e controlli coerenti con mouse e tastiera.
2. Verificare boot EFI, ingresso/uscita audio e salvataggi su VDI in VirtualBox.
3. Completare trasferimenti periodici USB, UVC e xHCI.
3. Spostare servizi di rete e archiviazione nei processi isolati.
4. Integrare VUS e VKI nel boot manager con chiavi di produzione e stato protetto.
5. Misurare latenza grafica, memoria e consumi per estendere VEMS e VGS.

Il browser offre fino a quattro schede con URL separati e ricarica l'URL quando si riattiva una scheda; cronologia e stato del caricamento sono ancora condivisi. Restano JavaScript, CSS e rendering completo delle pagine web. Il centro Aggiornamenti salva il canale e apre la corrispondente pagina Release GitHub; non rileva o installa automaticamente aggiornamenti. Le tre ISO vengono costruite dai rami main (Stable), beta e deve (Insider). Il boot ISO richiede UEFI attivo in VirtualBox; l'avvio QEMU/OVMF della CI non sostituisce la prova manuale in VirtualBox.

## Verifiche

La CI compila l'ISO e prova l'avvio UEFI in QEMU/OVMF; questo non equivale a una verifica in VirtualBox. I test camera assemblano pacchetti UVC sintetici, senza dispositivo USB reale. Il kernel riconosce le classi OHCI/EHCI/xHCI, ma il trasferimento live UVC non è completo. Il boot da ISO può raggiungere la UI senza disco persistente; il driver dati corrente è IDE PIO, non SATA/AHCI/NVMe.


## Prossimi incrementi

1. Riprodurre il boot dell'ISO in VirtualBox con EFI e documentare screenshot e log seriali; tenere separati i test di boot ISO, storage persistente e periferiche.
2. Aggiungere schede browser vere con stato separato per URL, cronologia, contenuto e caricamenti; poi migliorare layout, accessibilità e controlli, restando chiari sui limiti HTML/CSS/JavaScript.
3. Implementare EHCI USB 2.0 (reset, schedule, control/bulk/interrupt/isochronous transfer) e completare xHCI; aggiungere test hardware-in-the-loop, poi collegare UVC e verificare una webcam reale.
4. Aggiungere un driver SATA/AHCI oltre l'IDE PIO, montaggio e verifiche d'integrità dei volumi, recovery e backup.
5. Promuovere Beta a Stable solo dopo verifiche VirtualBox, storage e regressione UI; implementare l'updater in fasi con manifesto firmato, anti-rollback, staging A/B e rollback.
6. Aumentare il codice di proprietà aggiungendo componenti OS originali e misurando separatamente sorgente first-party, dipendenze vendorizzate e byte effettivamente linkati. Mantenere BearSSL per la crittografia finché non esistono alternative crittografiche revisionate: sostituirlo con crypto fatta in casa aumenterebbe il rischio.
