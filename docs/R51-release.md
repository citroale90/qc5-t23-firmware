# QC5 Linux 7.3.1 R51 · Kit completo per camere ancora originali

**Installazione diretta da SD** per QC5_YA_CODE_V82 con Ingenic T23DL, GC1084,
Wi-Fi USB AIC8800DC e NOR da 8 MiB. Stesso firmware della R50, ma in un pacchetto
completo: funziona anche su una gemella che sta ancora eseguendo il firmware di
fabbrica, cosa che il pacchetto R50 non poteva fare.

[Scarica QC5-R51-SD.zip](https://github.com/citroale90/qc5-t23-firmware/releases/download/r51-sd/QC5-R51-SD.zip)
· SHA-256 `93b188bbe9471b3479d9f07df762b6f2976a20b0ccf8d1710c06989e9c56ea51`
· [Verifiche](../native/R51-validation.json)

## Perché R51 esiste

La R50 è un delta: `aggiorna_qc5.py` ricostruisce la nuova immagine sul computer
usando i blocchi della R49 già presenti in `QC5UPD.BIN` sulla microSD abbinata
alla camera. Per questo la R50 richiede una QC5 **già nativa in R49** e non può
toccare una camera originale. La R51 porta lo stesso payload — byte identici —
dentro il kit completo estraibile, quindi la stessa firmware raggiunge anche le
unità originali con la sola estrazione.

## Come installare su una camera originale

1. SD FAT32 con tabella MBR, cluster 8–64 KiB, almeno 160 MiB liberi.
2. Estrai il **contenuto** dello ZIP direttamente nella **radice** della SD:
   in radice devono comparire `qc5-run` e la cartella `qc5-installer`, senza
   cartelle intermedie. Non copiare lo ZIP sulla scheda e non eliminare il file
   di avvio dal nome lungo (`system.bin;sh…#`).
3. Espelli, inserisci nella camera spenta, alimenta tenendo **Reset** e
   rilascialo dopo circa tre secondi.
4. Lascia alimentata almeno 15 minuti anche se la camera si riavvia. Il flash
   bianco iniziale non prova che l'installazione sia finita.
5. La camera legge e verifica due copie originali da 8 MiB in
   `qc5-backups/unit-XXXXXX`, poi scrive il firmware nativo. BOOT, WWW e PARAM
   non vengono toccati.

Wi-Fi e chiave SSH persistono in flash. `config.txt` non è nello ZIP per non
sovrascrivere impostazioni esistenti: copia `qc5-installer/config.txt.example`
se preferisci preparare la rete prima dell'accensione.

## Come aggiornare una QC5 già nativa (R44–R50)

Con la SD e il backup **della stessa unità**, dalla cartella estratta sul computer:

```sh
python3 aggiorna_qc5.py --sd "/percorso/SD"
```

Poi espelli, inserisci nella SUA camera spenta e accendi **senza Reset**.
La sola estrazione non attiva questa modalità. Non scambiare backup, PARAM o
identità fra telecamere. Il ripristino resta `ripristina_sd.py` e richiede
U-Boot integro.

## Cosa cambia rispetto alla R50

Nessuna modifica al firmware: kernel, driver radio, media, qualità immagine,
audio, PTZ e persistenza SSH/Wi-Fi restano i byte della linea R48/R49/R50.
Cambia il confezionamento, e due vincoli tecnici lo rendono non banale:

- **Caricatore.** `Q73BOOT.IMG` incorpora `QTU_PAYLOAD_SHA_BYTES`. Il caricatore
  R49 fissa l'immagine R49 (`ac122092…`), quindi rifiuterebbe il payload R51.
  Si riusa il caricatore pubblicato con la R50 (`9d607348…`), che fissa questo
  payload e condivide i primi 64 byte con quello R49: la policy di avvio
  esistente lo accetta senza modifiche a ENV.
- **Preparatore.** `prepare` chiama `checked_payload()`, che rifiuta con exit 71
  ogni immagine il cui SHA-256 differisca dal pin compilato. Il `prepare` della
  R49 è fissato su `ac122092…`, quindi è stato **ricompilato** per il payload R51:
  `ce30dd3df73381c6b6a822b2dcc23d64c1e098b4bc07a0283a16d8ba3adade2f`.

Prima di fidarsi della ricompilazione è stata verificata l'**equivalenza del
toolchain**: compilando con il payload R49, `build_preparer.py` rigenera il
`prepare` spedito nella R49 **byte per byte** (`93fb34eb…`) e anche il modulo
ENV (`ca84ea48…`). Zig 0.13.0 e `mipsel-linux-gnu-gcc` 12.2.0. La ricostruzione
del payload R51 usa solo asset pubblicati (base R49 + `recordings.delta` R50) e
produce `68f2202b…`, cioè il target dichiarato dalla R50. L'archivio è
deterministico: due build indipendenti danno lo stesso SHA-256.

## Test e limiti

Verifiche eseguite qui, senza camera né flash: ricostruzione del payload,
identici a due ricompilazioni del preparatore, gate di equivalenza sul release
precedente, e i sei casi di produzione del preparatore **eseguiti davvero** come
binario MIPS sotto `qemu-mipsel` tramite `--verify-payload` (payload corretto
exit 0; contenuto, troncato, troppo lungo, symlink e assente exit 71). Controprova
necessaria: il `prepare` della R49 sul payload R51 esce 71, quindi il pin lavora.
I controlli host sono in `tests/test_native_r51_full_package.py` e includono due
mutazioni che devono far fallire il test (pin vecchio, claim fisico ottimistico).

**Limite fisico.** Il payload R51 è quello collaudato su una QC5 reale con
l'aggiornamento nativo R49 → R50. L'installazione a freddo da firmware originale
con questo payload e con il preparatore rigenerato **non è stata ripetuta
fisicamente** in questa release. Host test e casi MIPS eseguiti non sostituiscono
quella prova. Nessun accesso alla camera e nessuna scrittura su flash durante la
costruzione di questo pacchetto.

## English summary

R51 delivers the **same firmware as R50** (recording settings on microSD, Samba
or FTP with folder browsing, archive playback, multi-select and delete-all, plus
the R49 day/night fix) in a **complete extract-to-SD kit**, so a camera still on
factory firmware can be installed without a PC. R50 was a delta and could only
update a camera already on native R49. The loader is the R50 loader, which pins
this payload and is accepted by the existing boot policy; the cold preparer was
rebuilt for this payload after proving the toolchain reproduces the shipped R49
binaries byte-for-byte. The cold factory installation of this payload has not
been physically repeated in this release, and no camera was touched to build it.
