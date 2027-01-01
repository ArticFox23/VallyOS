# Aggiornamenti di VallyOS / VallyOS updates

## Come funziona per l'utente
In **Impostazioni > Aggiornamenti**: scegli il canale (Stable = `main`, Beta = `beta`, Insider = `deve`),
premi **Invio** per cercare, **Invio** di nuovo per scaricare (solo il pacchetto di aggiornamento, circa 1 MB,
non la ISO), poi **Invio** per riavviare e installare. Al riavvio il sistema verifica la firma e avvia la
nuova versione; se questa non arriva alla prima schermata, il riavvio successivo torna da solo alla versione
precedente. File e impostazioni non vengono toccati.

## Come funziona dentro
* La CI pubblica, per ogni canale, una release "mobile" `update-stable|beta|insider` con tre file:
  `UPDATE.VUS` (manifesto di 44 byte: versione, dimensione, SHA-256), `UPDATE.SIG` (firma ECDSA P-256) e `UPDATE.EFI` (il kernel).
* Il kernel scarica il manifesto per controllare, poi firma e immagine per installare. Verifica firma, hash e
  che la versione sia piu nuova (anti-rollback), poi scrive i file nello slot libero (`DOCUMENTS/VUS0.*` o `VUS1.*`)
  e segna l'aggiornamento "in prova" in una variabile UEFI (`VallyOSUpdateState`).
* All'avvio il kernel sul supporto di boot (ISO) legge quello stato **prima** di uscire dai servizi UEFI; se c'e
  un aggiornamento installato o in prova lo rilegge dal disco, **ricontrolla la firma ad ogni avvio** e lo avvia.
  Lo stato "in prova" viene salvato prima dell'avvio: un blocco o un reset significano ritorno alla versione precedente.
* Quando il nuovo sistema raggiunge la prima schermata si conferma da solo e diventa permanente.
* Se scarichi una ISO piu recente dell'aggiornamento installato, la ISO ha la precedenza.
* Il numero di versione e il numero di esecuzione della CI (`VALLY_BUILD_VERSION`), sempre crescente fra i canali.

## Configurazione una tantum (serve a te, proprietario del repository)
Senza chiave gli aggiornamenti restano disattivati e la schermata lo dice.
1. `tools/vus_generate_key.sh` crea la coppia di chiavi e scrive la chiave **pubblica** in `kernel/update_key.h`.
2. Fai commit di `kernel/update_key.h` su `main`, `beta` e `deve`.
3. Aggiungi la chiave **privata** come secret `VUS_SIGNING_KEY` (`gh secret set VUS_SIGNING_KEY < vus-private.pem`),
   poi cancella la copia locale e conservane un backup. Non va mai nel repository (`*.pem` e ignorato).
4. Scarica e usa una ISO costruita **dopo** il passo 2: una ISO precedente non contiene la chiave.

## Limiti attuali
* Il kernel sul supporto di avvio (ISO) resta quello che fa da "boot manager": se la ISO e vecchia ma l'aggiornamento e
  installato, parte comunque l'aggiornamento, ma il supporto di avvio non e aggiornato (lo sara solo con una nuova ISO).
* L'avviso "Secure Boot" non cambia: l'immagine EFI non e firmata per Secure Boot, la firma VUS protegge solo la catena degli aggiornamenti.
* Il download usa lo stesso stack HTTPS/TLS del browser e del download ISO; richiede rete e orologio UEFI corretto.
* Test automatico (QEMU): `tests/update_boot_test.sh` (installazione, aggiornamento manomesso rifiutato, rollback).
