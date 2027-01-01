# Stato rispetto al dossier tecnico VallyOS

Verifica incrementale dei canali main (Stable), beta e deve (Insider). I tre rami sono allineati sullo stesso albero di codice di base; i build automatici producono una release per canale. Le funzioni parziali richiedono ulteriore verifica, inclusa VirtualBox.

| Area | Stato | Implementato e lavoro restante |
|---|---|---|
| Costituzione | Parziale | Accesso locale e impostazioni. Servono permessi per servizi e applicazioni, gestione delle chiavi e revisione indipendente della sicurezza. |
| Core ibrido x86-64/UEFI | Parziale | Processi ring 3, preemption, VEX1, IPC con permessi per destinatario e registro servizi. Restano syscall generali, servizi separati e limiti dinamici. |
| Memoria | Parziale | Allocatore di pagine, mapping per processo e protezione NX. Restano memoria virtuale generale e allocazione dinamica per processo. |
| VGS | Parziale | Finestre ridimensionabili, snap, titoli blu con superfici chiare, dock e Start, scorciatoie desktop, selezione visibile nelle impostazioni, wallpaper utente, tema e movimento ridotto. Restano compositing multi-finestra senza sfarfallio, notifiche, aree di sistema, animazioni robuste e accessibilità completa. |
| VOFS | Parziale | VOFS2 con dati binari, cestino, versioni e copie cifrate VLT1 su richiesta. Restano cifratura del volume, compressione e lettura FAT32/exFAT/NTFS. |
| Accessibilità e UX | Parziale | Inglese/italiano, movimento ridotto, wallpaper selezionabili e salvati, puntatore grande ad alto contrasto, evidenza distinta della selezione nelle impostazioni e Start ancorato al pulsante. Il font resta bitmap 5×7. Prossimi passi: font scalabile e antialias, scala UI, focus da tastiera in ogni app, lettore schermo e messaggi d'errore comprensibili. |
| VEMS | Parziale | Profili del timer con riduzione durante inattività. Restano misure energetiche, gestione CPU, batteria e ibernazione. |
| VUS | Parziale | Controllo, download e installazione dal menu Aggiornamenti: manifesto ECDSA P-256 + SHA-256 verificato ad ogni avvio, antirollback, slot A/B su VOFS, avvio di prova con ritorno automatico, test QEMU. Serve la chiave pubblica (`tools/vus_generate_key.sh`). Restano: Secure Boot, niente aggiornamento del supporto di avvio/ISO, nessun canale di recupero manuale, prova su VirtualBox. |
| Boot Manager / VKI | Parziale | Avvio UEFI e macchina a stati per prova e ritorno allo slot confermato. Restano persistenza protetta e integrazione nel boot manager. |
| Servizi e driver | Parziale | PCnet, rete, AC'97, HD Audio e OHCI con enumerazione delle porte root. Inventario xHCI in sola lettura e analisi dei descrittori UVC. Editor e calcolatrice usano processi ring 3. Restano streaming UVC, trasferimenti xHCI, hub, EHCI, Wi-Fi e isolamento dei driver. |
| Assistente | Non implementato | Previsto opzionale e sotto controllo dell'utente. |

## Avanzamento stimato e lavori orientati agli utenti

Stima indicativa al 31 dicembre 2026: **25% complessivo**. È la media semplice delle 11 aree della tabella, stimate rispetto alle funzioni descritte nel dossier; misura copertura funzionale del prototipo, non qualità o prontezza per clienti. Le stime per area sono: Costituzione 15%, Core 25%, Memoria 30%, VGS 35%, VOFS 30%, Accessibilità/UX 40%, VEMS 20%, VUS 25%, Boot/VKI 30%, Driver/servizi 25%, Assistente 0%. Il lavoro di questo incremento ha migliorato VGS e UX; i driver e i servizi non cambiano, quindi l'avanzamento totale resta arrotondato al 25%.

### Prossimi lavori importanti per chi usa il sistema

1. **Testo e accessibilità:** aggiungere un font scalabile con antialias e dimensioni UI; rendere evidente il focus con mouse e tastiera in ogni app; completare navigazione da tastiera, contrasto e lettore schermo.
2. **Impostazioni e stato del sistema:** rendere ogni voce una pagina con stato reale e azioni disponibili; separare notifiche, rete e audio in pannelli coerenti; non mostrare controlli per capacità non supportate.
3. **Desktop e finestre:** verificare Start ancorato al proprio pulsante a ogni risoluzione; completare snap a metà/quadranti, ripristino geometria, minimizza e anteprima finestre senza ridisegni intermittenti.
4. **File personali:** ricerca, cestino con svuota/ripristina, backup e ripristino guidati, montaggio dei supporti rimovibili e messaggi chiari quando lo storage è solo RAM.
5. **Rete e browser:** configurazione Wi-Fi quando esiste il driver, stato di connessione spiegato, gestione certificati e orologio, timeout/cancel per pagine bloccate e cronologia separata per scheda.
6. **Hardware e alimentazione:** volume e dispositivi audio, luminosità solo quando esposta dal firmware, batteria e sospensione/risveglio, stampanti e Bluetooth dopo i rispettivi driver.
7. **Prima configurazione e supporto:** guida iniziale per utente, lingua, fuso e rete; diagnostica esportabile con anteprima e rimozione dei dati personali; modalità di recupero accessibile se un'app si blocca.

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
