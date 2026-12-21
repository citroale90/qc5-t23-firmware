# QC5 Linux 7.3.1 R50 · Registrazioni

**Aggiornamento dalla R49 nativa** per QC5_YA_CODE_V82 con Ingenic T23DL, GC1084, Wi-Fi USB AIC8800DC e NOR da 8 MiB. Il pacchetto richiede la microSD R49 abbinata alla telecamera. Non installarlo su firmware di fabbrica, su altri modelli o su una scheda vuota.

[Scarica QC5-R50-SD.zip](https://github.com/citroale90/qc5-t23-firmware/releases/download/r50-sd/QC5-R50-SD.zip) · [SHA-256](https://github.com/citroale90/qc5-t23-firmware/releases/download/r50-sd/QC5-R50-SD.zip.sha256) · [Verifiche](../native/R50-validation.json)

## Come aggiornare

1. Spegni la QC5. Inserisci nel computer la microSD che usi con la R49. Fai una copia privata della scheda e controlla che restino almeno 32 MiB liberi sulla microSD. Conserva i file originali, comprese le due letture della memoria della singola camera.
2. Scarica lo ZIP dagli allegati della versione GitHub. Estrai la cartella sul computer, fuori dalla scheda. Apri il terminale nella cartella che contiene `aggiorna_qc5.py`. Usa Python 3.9 o successivo. Sostituisci `PERCORSO_SD` con il percorso della scheda, ad esempio `/Volumes/QC5` su macOS.
3. Controlla la scheda senza modificarla.

   ```sh
   python3 aggiorna_qc5.py --sd "PERCORSO_SD" --check
   ```

4. Se il controllo riesce, prepara la scheda con il comando seguente.

   ```sh
   python3 aggiorna_qc5.py --sd "PERCORSO_SD"
   ```

5. Attendi il messaggio di conferma. Espelli la scheda, inseriscila nella stessa QC5 spenta e accendi senza premere Reset. Lascia spazio per la calibrazione della testa e mantieni stabile l'alimentazione durante l'aggiornamento. Attendi fino a 15 minuti prima di intervenire.
6. Riapri la WebUI e ricarica la pagina. In **Registrazioni** compare **Impostazioni registrazione**. Controlla che la destinazione e la modalità corrispondano alle tue preferenze.

Il programma ricostruisce la R50 sul computer usando i blocchi della R49 già presenti in `QC5UPD.BIN`. Verifica le impronte dell'immagine, il caricatore, le due copie del backup e l'abbinamento con la capsula di recupero. Salva i vecchi file di aggiornamento nella cartella `qc5-backups/before-r50-…` e abilita l'aggiornamento una sola volta dopo la rilettura. Il pacchetto pubblico non contiene backup o impostazioni di una telecamera.

Se il controllo fallisce, fermati e conserva i file della scheda. Non usare il backup di un'altra unità. Se la preparazione si interrompe durante la scrittura, verifica la scheda sul computer e recupera la copia privata prima di riaccendere la camera. Per il recupero del firmware conserva il kit abbinato alla singola QC5.

## Come usare Registrazioni

* Scegli **Disattivata**, **Su movimento** o **Continua**. Per il movimento puoi regolare sensibilità e secondi dopo l'evento. La durata massima del segmento rimane 60 secondi.
* Scegli **microSD**, **NAS · Samba** o **Server FTP**. Inserisci l'indirizzo e i dati di accesso del tuo server. Per Samba indica anche il nome della condivisione. Premi **Sfoglia**, apri la cartella desiderata e scegli **Usa questa cartella**. Controlla la destinazione mostrata, inclusa la sottocartella dedicata alla camera. Solo **Salva** applica le modifiche.
* Tieni inserita la microSD anche con una destinazione remota. La QC5 registra prima sulla scheda e invia i nuovi segmenti completati al server. Cambiare destinazione lascia al loro posto i video già presenti.
* **Aggiorna lista** mostra i file completati della destinazione salvata. Puoi riprodurli, caricare altre pagine e selezionare singoli filmati su più pagine. La diretta nel browser si sospende durante la riproduzione.
* **Elimina tutto** esamina tutte le pagine dell'archivio scelto, comprese quelle ancora da aprire. Verifica destinazione e numero di file prima di confermare. L'eliminazione è definitiva. Tieni aperta la pagina fino alla fine. Un'interruzione lascia eliminati i file già rimossi.

Per Samba usa SMB3 con firma. Per FTP occorre un server passivo con MLSD e SIZE. FTP trasmette credenziali e filmati in chiaro. Usa una rete fidata e un account dedicato alla cartella delle registrazioni. La WebUI permette a chi la raggiunge di gestire le impostazioni e cancellare i filmati. Le credenziali sono conservate sulla microSD. Proteggi anche le copie della scheda.

## Test e limiti

Il percorso R49 → R50 è stato collaudato su una QC5 V82. La prova in RAM ha verificato le richieste di lettura. Dopo l'aggiornamento sono stati controllati la ricevuta, la versione del servizio, le impronte delle aree protette, lo stato della calibrazione e la conservazione di configurazione ed elenco dei filmati. Sulla camera reale le eliminazioni sono state annullate prima della conferma. Salvataggi, navigazione Samba/FTP ed eliminazioni sono stati provati con archivi isolati. La riproduzione è stata provata in Chrome con un file MKV di laboratorio.

## English summary

The **R49 → R50 native update** requires the original paired R49 card and at least 32 MiB of free space. Back up the entire card privately, extract the release ZIP on the computer and run the two commands above in order, replacing `PERCORSO_SD` with the card mount point. Stop on any error. Eject the prepared card and start the same powered-off camera with the card inserted and Reset released. Leave the head clear and power stable. Allow up to 15 minutes. This package cannot install over factory firmware.

Open **Recordings → Recording settings**. Choose disabled, motion or continuous, then microSD, Samba or FTP. Browse folders and save explicitly. Keep the card inserted for all destinations. The camera exports newly completed segments from the card. Delete all includes every page of the saved archive and requires confirmation. Use only a trusted network. FTP sends credentials and video in clear text.

## Portal rebuild for developers

The portal used Zig 0.13.0 and the existing MIPS soft-float build of [libsmb2](https://github.com/sahlberg/libsmb2). Set `SMB_INC` to the directory containing the smb2 headers and `SMB_LIB` to the path to the compatible static archive. Run from the repository root. The static dependency, toolchain and complete native firmware build inputs are external.

```sh
P=native/media/native-integrated
zig cc -Os -UNDEBUG -static -s -target mipsel-linux-musl -mcpu=mips32 \
  -I native/common "$P/frontend-features.c" native/common/qc5_network_policy.c \
  native/common/qc5_wifi_store.c -msoft-float -ffunction-sections -fdata-sections \
  -Wl,--gc-sections -I"$SMB_INC" "$P/native-features/nas-play.c" "$SMB_LIB" \
  -o qc5-native-portal
```

The archive used for validation had SHA-256 `e4aeee5a0b16e8a9466d76f769375f93b6344fb82a87a85a2684e2a99f1a4b5e`. The [validation record](../native/R50-validation.json) includes the portal hash. See [recording fixtures](../tests/recordings/README.md) and [native build limits](../native/README.md).
