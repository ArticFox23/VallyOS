# Audio, camera e menu

In VirtualBox, a macchina spenta, aprire Impostazioni → Audio. Abilitare l'audio, l'uscita e l'ingresso, quindi scegliere Intel AC'97 oppure Intel HD Audio. Verificare sul sistema host il permesso del microfono per VirtualBox. In Studio audio usare T per il tono di prova, R per registrare, X per fermare e S per salvare in DOCUMENTS con un nome progressivo `RECORD0001.WAV`, `RECORD0002.WAV` e così via. Il misuratore mostra il picco durante la registrazione. Il supporto HD Audio usa i mapping MMIO di identità forniti dal firmware e codec analogici con percorsi rilevabili. Il formato WAV supportato è PCM stereo 48 kHz a 16 bit.

La Fotocamera è accessibile dal menu Start. T mostra un'immagine di prova e S la salva in DOCUMENTS con un nome progressivo come `CAMERA0001.BMP`. Il percorso UVC YUY2 valida e ricompone i payload entro 320×240. Il trasporto USB host per UVC non è completo: il sistema può rilevare alcune interfacce, ma non acquisisce ancora il flusso di una webcam reale. USB 2.0/EHCI e trasferimenti xHCI isocroni restano da implementare.

Il tasto destro apre il menu su desktop e finestre. Da Personalizza menu si possono mostrare o nascondere le voci opzionali. La scelta è salvata in MENU.CFG su VOFS. Il menu file include le azioni applicabili al file selezionato. Invio apre direttamente i file associati sul desktop.
