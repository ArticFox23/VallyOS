# Sicurezza di VallyOS

VallyOS è un prototipo didattico in fase di sviluppo. La branch `codex/kernel-foundation` non è pronta per proteggere dati sensibili e non deve essere presentata come un sistema operativo “bunker” o sicuro per la distribuzione a utenti.

## Stato attuale e limiti

- L’accesso usa un singolo account salvato in una variabile UEFI. Non esistono selezione multiutente, ruoli amministrativi o isolamento tra utenti.
- Il verificatore della password è un hash FNV-1a a 64 bit senza salt: non resiste agli attacchi offline. I dati dell’account non sono cifrati.
- VallyFS salva file in chiaro. La cancellazione sovrascrive il contenuto allocato quando possibile, ma non è una cancellazione forense garantita e non sostituisce la cifratura del disco.
- Il kernel e le applicazioni non hanno ancora separazione di privilegi o un modello di processi isolati.
- Il probe PCnet rileva e resetta la scheda; non trasmette/riceve pacchetti e non offre DHCP, DNS o accesso Internet.
- L’avvio sicuro, la verifica degli aggiornamenti, la cifratura del VDI e una revisione indipendente della sicurezza non sono implementati.

## Condizioni minime prima di distribuire una ISO come sistema sicuro

1. Definire il modello di minaccia e la procedura di recovery delle chiavi.
2. Sostituire il verificatore password con una derivazione lenta e salata, usando sale generato da una sorgente crittografica; migrare gli account esistenti senza trasformare il vecchio hash in credenziale valida.
3. Implementare cifratura autenticata del volume e gestire chiavi, backup e reset senza memorizzarle insieme ai dati cifrati.
4. Aggiungere isolamento memoria/processi, controlli di accesso e una superficie d’attacco ridotta.
5. Completare il driver DMA PCnet e lo stack con parsing limitato e verificato; aggiungere test di pacchetti malformati prima di abilitare la rete.
6. Verificare Secure Boot e la catena di aggiornamento firmata; eseguire test automatici, fuzzing dei parser e revisione indipendente.
7. Pubblicare solo dopo aver verificato build riproducibili, installazione, aggiornamento, recovery e gestione della cancellazione dati.

Le raccomandazioni di autenticazione e cifratura devono essere confrontate con standard attuali e con un modello di minaccia esplicito prima di dichiarare una release sicura.
