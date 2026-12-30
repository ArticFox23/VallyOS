# Stato dei componenti di sistema

## USB

Il driver OHCI rileva il controller PCI e enumera i dispositivi collegati direttamente alle porte root. Il comando USBSCAN nel terminale riporta il numero di dispositivi enumerati. La Fotocamera cerca un'interfaccia video con C. Sono disponibili trasferimenti di controllo fino a 512 byte. Il driver usa DMA limitato a una pagina allocata dal kernel.

Non sono ancora presenti hub, xHCI, trasferimenti periodici o isocroni e streaming UVC. Una webcam rilevata non produce ancora un'anteprima reale. In VirtualBox occorre selezionare un controller USB compatibile OHCI e collegare il dispositivo alla VM. Le webcam ad alta velocità richiedono un controller successivo.

## Processi e servizi

Il kernel può concedere a un processo il diritto IPC verso specifici processi. Il riutilizzo di uno slot revoca le autorizzazioni precedenti. Il kernel registra fino a otto servizi e la syscall 7 risolve un servizio solo se esiste un permesso verso il proprietario. La syscall 5 restituisce anche l'identificativo del mittente in RSI. Il servizio dimostrativo usa autorizzazioni esplicite.

Il registro è interno al kernel. I servizi di rete, disco e grafica non sono ancora stati trasferiti in processi separati. Le applicazioni non possono concedersi permessi.

## VOFS

Dal clic destro su un file scegliere Copia cifrata / decifrata. Inserire una frase segreta di almeno 12 caratteri. Si crea un nuovo file con suffisso .VLT, oppure si recupera il nome originale decifrando. Il file di origine rimane intatto. Il sistema rifiuta una destinazione già esistente. La dimensione massima della copia è limitata a 4096 byte compresa l'intestazione.

Il formato VLT1 usa AES-256-GCM, un salt di 16 byte e un nonce di 12 byte generati dal DRBG inizializzato dal firmware. La chiave deriva dalla frase con PBKDF2-HMAC-SHA256 a 600000 iterazioni. L'intestazione è autenticata. La chiave temporanea viene cancellata dopo l'uso. Se manca la sorgente casuale sicura, la cifratura viene rifiutata. Il file originale, i nomi, i metadati e gli altri file non sono cifrati. Non esiste ancora la cifratura trasparente del volume o un deposito hardware delle chiavi.

## VUS e VKI

Il verificatore VUS controlla formato, versione minima, lunghezza, SHA-256 ed ECDSA P-256 su un manifesto di 44 byte. Il chiamante deve fornire una chiave pubblica attendibile già predisposta. Lo stato VKI gestisce una prova di avvio dello slot candidato e il ritorno allo slot confermato se la prova non viene confermata.

Queste API sono coperte da test ospitati. La chiave di produzione, la persistenza atomica dello stato, la protezione antirollback e l'integrazione nel boot manager devono ancora essere predisposte. Il codice non installa aggiornamenti né modifica l'avvio corrente.

Lo strumento tools/vus_manifest.py crea e verifica manifest offline con OpenSSL. Il comando sign richiede immagine, chiave privata P-256, prefisso di uscita e numero di versione. Il comando verify richiede immagine, chiave pubblica PEM, manifest e firma. L'opzione --minimum rifiuta versioni minori o uguali alla soglia. Conservare la chiave privata fuori dal repository.

## VGS e VEMS

La presentazione grafica evita di riscrivere i pixel invariati quando è disponibile un buffer di confronto. L'opzione Movimento ridotto disabilita l'animazione delle finestre e viene salvata in VOFS. Il tema ad alto contrasto resta disponibile in Aspetto. Le impostazioni mostrano sezioni e descrizioni. I menu contestuali offrono azioni pertinenti e opzioni salvate.

VEMS riduce la frequenza del timer nei profili bilanciato e risparmio dopo un periodo di inattività. Ripristina la frequenza quando arriva input o quando audio o processi sono attivi. Non misura ancora i consumi elettrici e non gestisce batteria o stati energetici della CPU.

## Audio e browser

HD Audio privilegia i pin microfono collegati e configura la polarizzazione disponibile. VirtualBox deve avere ingresso e uscita audio abilitati e il sistema host deve consentire l'uso del microfono. In Studio audio usare R per registrare, X per fermare e S per salvare.

Il browser corregge la lettura degli attributi dei link e la chiusura dei blocchi script e style. Le ricerche usano la versione testuale di DuckDuckGo. Il motore resta testuale e non esegue JavaScript o CSS. Le pagine che richiedono questi componenti possono risultare incomplete.

La navigazione fallita mostra una pagina di errore e cancella i collegamenti precedenti. I collegamenti possono essere aperti facendo clic sul testo o sul numero. Il menu contestuale della barra del titolo offre i controlli della finestra e le azioni dell'applicazione. La barra delle applicazioni offre impostazioni, aspetto e gestione attività. Le azioni aggiuntive si configurano in Impostazioni, Menu contestuali.

La Fotocamera inventaria i controller USB PCI e segnala quelli non supportati. Il rilevamento non equivale alla cattura. Lo streaming UVC e i driver xHCI ed EHCI restano da implementare. Lo Studio audio segnala le registrazioni prive di segnale e mostra il livello durante la cattura.

## Navigazione e dispositivi

Le richieste del browser usano un worker cooperativo. Durante le attese di rete il ciclo grafico può gestire input e cambio finestra. Esc annulla la richiesta. Le scritture su disco restano sincrone.

Studio audio permette di riprodurre la registrazione in memoria con P. S salva il WAV. Su VOFS legacy viene salvata una breve anteprima compatibile con il limite di 4096 byte. Su VOFS2 viene conservata la registrazione completa. Le foto BMP vengono ridotte se il formato del volume impone un limite.

La fotocamera mostra le capacità xHCI rilevate e i descrittori UVC disponibili. Il controller xHCI viene interrogato in sola lettura. Non sono ancora implementati i trasferimenti xHCI e lo streaming UVC, quindi la presenza del dispositivo non garantisce la cattura.

I collegamenti HTTPS diretti a file ISO9660 fino a 16 MiB sono salvati in Documenti su VOFS2. Le risposte chunked non sono supportate. Il download non monta né avvia l'immagine.

## Aggiornamenti e log

Il comando UPDATESTAGE verifica UPDATE.EFI, UPDATE.VUS e UPDATE.SIG nella cartella Documenti e prepara il candidato. Occorre incorporare una chiave pubblica P-256 attendibile in kernel/update_key.h. Lo strumento tools/vus_key_header.py genera l'intestazione dalla chiave pubblica PEM. La chiave privata deve restare fuori dal repository. Senza chiave il comando rifiuta l'operazione. Lo staging non modifica il boot e non applica ancora una soglia antirollback.

Per inviare i log a un repository autorizzato usare LOGTOKEN, LOGREPO e, se necessario, LOGBRANCH nel terminale. LOGUPLOAD avvia l'invio esplicitamente. LOGTOKEN OFF cancella il token dalla memoria. Usare un token limitato al repository e con permesso di scrittura dei contenuti. I log possono contenere dati sensibili. Non inviare il token in chat.

## Release, canali e Update Center

Il workflow `.github/workflows/iso-build.yml` pubblica ISO permanenti nelle GitHub Releases. `main` produce Stable; `beta` e `Dev-version` producono prerelease Beta e Insider. Impostazioni > Aggiornamenti conserva uno dei tre canali e apre la pagina Releases filtrata per quel canale. L'installazione della ISO è manuale. Un aggiornamento in-place richiede un pacchetto EFI firmato, una chiave pubblica di produzione e un percorso di scrittura dal volume VallyOS alla ESP; il placeholder della chiave mantiene la verifica e l'installazione disabilitate.

## Quota del codice

Eseguire `python tools/code_ownership.py` per contare righe first-party in `kernel/` e `boot/uefi/` contro le sorgenti BearSSL incluse dal Makefile. Il conteggio esclude test e documentazione; non equivale alla quota di byte nel binario. Il linker ora rimuove sezioni BearSSL non referenziate, per ridurre il codice di terze parti effettivamente incluso. BearSSL resta sorgente modificabile, ma non è codice scritto dal progetto.
