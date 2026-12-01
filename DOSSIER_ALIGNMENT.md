# Verifica di allineamento al Dossier tecnico VallyOS

Questo documento confronta il codice presente nel branch `codex/kernel-foundation` con gli obiettivi del dossier. È una verifica incrementale, non una dichiarazione di conformità. Gli stati descrivono ciò che il prototipo fa oggi; ogni passaggio a “implementato” richiede codice e una verifica appropriata.

## Principi e costituzione

| Requisito | Stato iniziale | Evidenza / lavoro necessario |
|---|---|---|
| Controllo dell’utente, privacy predefinita e aggiornamenti non invasivi | Parziale | Accesso e impostazioni esistono; non ci sono ancora permessi per-processo, isolamento o un aggiornamento che chieda consenso. |
| Sicurezza prioritaria e spiegazioni comprensibili | Parziale / rischio aperto | TLS usa BearSSL e le risposte HTTP con framing ambiguo vengono rifiutate. ESC annulla l’attesa HTTPS e un limite complessivo interrompe server che non rispondono. L’hash credenziali è ancora FNV-1a non adatto a password: serve migrazione del formato account verso KDF salata standard, senza bloccare gli account esistenti. |
| Efficienza, compatibilità con hardware non recente e semplicità | Parziale | UEFI x86-64, input PS/2 e PCnet sono supportati; il profilo timer cambia la frequenza dei tick, non il consumo o la frequenza CPU. |
| Codice leggibile, documentato e verificabile | Da migliorare | Mancano contratti e confini stabili fra kernel, servizi, driver e applicazioni. `kernel/main.c` registra le transizioni UI e l’uscita dalle schermate app (`APP_LEAVE`), con tasto e stato del mouse; i log restano nel filesystem RAM e non sopravvivono a uno spegnimento improvviso. |

## Architettura e componenti

| Area del dossier | Stato iniziale | Evidenza / lavoro necessario |
|---|---|---|
| Kernel ibrido, nucleo protetto e moduli separati | Non raggiunto | Le schermate sono gestite da un unico percorso in `kernel/main.c`; il task manager segnala che non esiste uno scheduler. Servono prima confini di servizio, memoria protetta, IPC e attività pianificate. |
| Target x86-64/UEFI | Implementato in forma prototipale | Bootloader e kernel EFI sono compilati separatamente. La firma/verifica dell’immagine kernel descritta dal dossier non è ancora una funzione del progetto. |
| Vally Graphical System (VGS) a livelli | Parziale | Il window manager in `kernel/main.c` mantiene finestre visibili/minimizzate e snap; lo stack Z è esplicito e Start si sovrappone alle finestre aperte. Il percorso di ridisegno completo usa ora un back buffer, che limita il flicker durante spostamento e resize; manca ancora un compositor con danni parziali e sincronizzazione col refresh. Driver grafici modulari e framework applicativo separato sono da realizzare. |
| Vally Object File System (VOFS) originale | Parziale | `kernel/partition.c` valida GPT in sola lettura (signature, CRC di header/entries primaria e di backup, puntatori reciproci, GUID disco, uguaglianza delle entry, limiti e overlap) e riconosce un GUID tipo partizione VallyOS dedicato. I test CI rifiutano CRC backup errato e copie divergenti prima di qualsiasi scrittura VOFS. VOFS può usare quell'intervallo e controlla ogni LBA rispetto ai limiti della partizione; mantiene anche il percorso legacy su disco grezzo con MBR vuoto e area riservata vuota. Nessuna tabella partizioni esistente viene modificata. In assenza di partizione compatibile si usa RAM; file e cartelle si perdono al riavvio e solo `DOCUMENTS/NOTE.TXT` ha una copia UEFI speciale. La UI non crea/ridimensiona partizioni; mancano journal, transazioni atomiche, permessi e recupero dopo interruzioni. |
| Vally Energy Management System (VEMS) | Non raggiunto | Le opzioni “prestazioni” regolano i tick del timer; gestione frequenza CPU, batteria, sospensione e ibernazione non risultano implementate. |
| Vally Update System (VUS) e aggiornamenti atomici | Non implementato | Mancano updater, manifest firmato, staging nell'inactive slot, verifica al boot, commit/rollback e pagina Windows Update in Impostazioni. Il prossimo disegno deve usare slot A/B e verifica crittografica offline della firma, con consenso prima del riavvio; non deve sovrascrivere l'immagine in uso. Richiede storage affidabile e boot manager capace di selezionare/ripristinare lo slot. |
| Boot Manager e immagine VKI | Parziale | UEFI avvia file EFI separati; il formato `vally.kernel`, la verifica immagine firmata e la selezione/rollback A/B previsti dal dossier non sono presenti. Il target `make iso` prepara una ISO El Torito UEFI con ESP FAT; richiede `mkfs.fat`, mtools e `xorriso`. Il run GitHub Actions 21 ha verificato il boot con QEMU/OVMF fino al marker della prima schermata di accesso/configurazione; l'hardware fisico non è verificato. |
| Servizi e driver | Parziale | PCnet, DHCP/IPv4, DNS, ICMP, UDP e un TCP minimale sono nel kernel; Wi-Fi e audio non sono disponibili. Il browser estrae testo e link da HTML, supporta query web e TLS; le risposte HTTP con framing ambiguo sono rifiutate e i corpi chunked o Content-Length troncati possono essere mostrati in modo parziale se TLS è rimasto verificato e il buffer si è riempito. Lo stack non implementa layout/CSS/JavaScript; siti grandi o dinamici possono fallire o risultare incompleti. La conversione dell’orologio usa l’epoca richiesta da BearSSL. HTTPS usa BearSSL, sorgente fissata a una revisione nel Makefile. |

## Dipendenze e autonomia

La risposta HTTP del browser rifiuta framing ambiguo (`Content-Length` duplicato o combinato con `Transfer-Encoding`) e limita il download a 128 KiB; una risposta dichiarata più grande può essere mostrata come testo parziale solo se TLS è rimasto verificato e il buffer si è riempito. La ricerca usa l’HTML statico di Google; non esegue JavaScript e non supera challenge anti-bot. Il run GitHub Actions 21 ha compilato il progetto e verificato il boot dell'ISO in QEMU/OVMF fino alla prima schermata. Questo non prova la compatibilità con server web generici.


BearSSL è una dipendenza di compilazione esterna, non un servizio remoto richiesto durante l’uso. La revisione è fissata nel Makefile, ma il build la scarica da un host GitHub e non ne verifica ancora un hash locale. Per TLS e X.509 non verrà sostituita con crittografia fatta in casa: prima servono una valutazione di sicurezza, requisiti e verifiche indipendenti. Le parti Vally-specifiche (driver PCnet, stack IP/TCP, browser, filesystem e UI) restano codice del progetto. Una successiva decisione può ridurre la dipendenza di build vendorizzando una revisione verificata e rispettandone la licenza.

## Ordine di lavoro proposto

La schermata di login continua a usare un hash FNV-1a a 64 bit per le password: non è una protezione adeguata contro attacchi offline. La sostituzione richiede una migrazione versionata degli account e va completata prima di distribuire il sistema a clienti. Il browser resta esecuzione sincrona nel loop del kernel: annullamento e timeout limitano il blocco di rete ma non costituiscono isolamento di processo. Dalla schermata Log l'utente può inviare esplicitamente i log al repository GitHub configurato (`LOGTOKEN`, poi `U`); non avviene un invio automatico periodico. Il token è volatile. La UI Start è stata ridotta alle applicazioni d'uso comune e le pagine di sistema sono raggruppate in Impostazioni; il click del mouse deve raggiungere tutte le 11 righe impostazioni. Google ha restituito HTTP 200 e il parser ha prodotto `PAGE_OK` nei log forniti; questo prova una risposta HTTP per Google, non la compatibilità generale del browser. La modifica che estende il click mouse alle nuove voci Impostazioni è coperta da build e boot QEMU/OVMF nel run GitHub Actions 21. Processi separati e scheduler, memoria protetta, VOFS su dischi partizionati e recupero dopo interruzioni restano da realizzare.


1. Stabilizzare la UI VGS prototipale e mantenere il focus/Z-order coerente; verificare il flusso di build dopo ogni modifica.
2. Definire interfacce e ownership per driver, servizi e UI; documentare i limiti prima di introdurre processi.
3. Costruire memoria protetta, scheduler e IPC, prerequisiti per il kernel ibrido e l’isolamento.
4. Evolvere VOFS con persistenza, permessi, integrità e recupero, preservando i dati.
5. Separare VGS e servizi; progettare VEMS con misure reali del dispositivo.
6. Implementare VUS solo quando rete e storage supportano staging, verifica, rollback e consenso utente.

La gestione GPT è una base di scoperta e confinamento: non modifica la tabella; creazione e ridimensionamento richiedono UI di conferma e protezioni dei dati. Il target ISO è stato avviato con QEMU/OVMF in CI fino alla prima schermata, ma non su hardware fisico. Gli artifact ISO/EFI e diagnostici del run sono temporanei (14 giorni); i tag `v*` sono predisposti per generare una release con checksum SHA-256. Ogni modifica deve aggiornare la riga interessata con file, comportamento verificato e limiti rimasti. Non si dichiara una funzione pronta solo perché esistono una schermata, un comando o un nome nel codice.
