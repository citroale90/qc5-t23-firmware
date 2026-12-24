# QC5 Linux 7.3.1 R52 · Kit completo con calibrazione PTZ rimandata al video stabile

**Installazione diretta da SD** per QC5_YA_CODE_V82 con Ingenic T23DL, GC1084,
Wi-Fi USB AIC8800DC e NOR da 8 MiB. Stesso principio della R51: il firmware introdotto
dal delta R52 arriva anche su una camera che sta ancora eseguendo il firmware di
fabbrica, con la sola estrazione dello ZIP.

[SHA-256 `ab9894d0067795436823ad50e79420fbc203797729417fcc6629bc69dd79caf6`](https://github.com/citroale90/qc5-t23-firmware/releases/download/r52-sd/QC5-R52-SD.zip)
· 5.204.845 byte · [Verifiche](../native/R52-validation.json)

## Cosa cambia la R52

* **Calibrazione dopo il video stabile.** All'avvio il portale aspetta tre campioni
  progressivi del codificatore distribuiti su almeno 1,5 secondi prima di muovere la
  testa (`native-actuators/video-gate.h`). Una produzione ferma, reinizializzata o
  assente azzera l'intera finestra: non invecchia, si riparte da capo.
* **Un solo arresto per guasto fissato.** Con un errore del contatore il controllore
  PTZ invia una sola richiesta di arresto; il codice di errore resta quello originale,
  la posizione rimane ignota finché non viene richiesta una nuova calibrazione esplicita.
* **Filtro IR fermo durante l'avvio del video.** Il giorno/notte non muove il filtro
  mentre il flusso sta partendo o con un arresto in sospeso.
* Restano le impostazioni di registrazione su microSD, Samba o FTP con **Sfoglia**,
  l'archivio con riproduzione, selezione multipla ed **Elimina tutto**, e la
  correzione **Giorno → Notte manuale → Auto** della R49.

Kernel, driver radio, media, qualità immagine e audio restano quelli della linea
R48/R49/R50; cambiano il programma media (portale) e il proprietario PTZ.

## Installare su una camera ancora originale

1. SD FAT32 con tabella MBR, cluster 8–64 KiB, almeno 160 MiB liberi.
2. Estrai il **contenuto** dello ZIP nella **radice** della SD: in radice devono
   comparire `qc5-run` e la cartella `qc5-installer`, senza cartelle intermedie.
   Non copiare lo ZIP sulla scheda e non eliminare il file di avvio dal nome lungo.
3. Espelli, inserisci nella camera spenta, alimenta tenendo **Reset** e rilascialo
   dopo circa tre secondi.
4. Lascia alimentata almeno 15 minuti anche se la camera si riavvia. La camera salva
   e verifica due copie originali da 8 MiB in `qc5-backups/unit-XXXXXX`. BOOT, WWW e
   PARAM non vengono scritti.

Dopo l'avvio, se il flusso non è ancora stabile, la WebUI risponde
**«Attendo un flusso video stabile prima della calibrazione»** e **Stop** annulla la
calibrazione rimandata invece di avviarla.

## Aggiornare una QC5 già nativa (R44–R51)

Con la SD e il backup **della stessa unità**, dalla cartella estratta sul computer:

```sh
python3 aggiorna_qc5.py --sd "/percorso/SD"
```

Poi espelli, inserisci nella SUA camera spenta e accendi **senza Reset**.
Il kit completo scrive l'immagine intera, quindi non dipende dai blocchi presenti
sulla scheda. Il delta R52 originale richiedeva una camera in R50: il suo controllo
fissa `Q73BOOT.IMG = 9d607348…` e payload `68f2202b…`, cioè esattamente i byte che
installa la R51, quindi anche una camera aggiornata con la R51 lo soddisfa.

## Vincoli tecnici verificati

* `Q73BOOT.IMG` incorpora `QTU_PAYLOAD_SHA_BYTES`: il caricatore R52 (`e83c5c20…`)
  fissa il payload `9f4ff76c…` e ha i primi 64 byte identici ai caricatori R49/R50,
  quindi la policy di avvio esistente lo accetta senza modifiche a ENV.
* `prepare` verifica la stessa impronta e rifiuta con exit 71 ogni immagine diversa:
  quello della R51 non può preparare la R52. Nuovo preparatore:
  `851b61ddc6568aa12eea15e0770340a9768a4b6e92a5bf7550cc970bf4fd2127`.
* **Gate di equivalenza rieseguito sul release corrente**: ricompilando con il payload
  R51, `build_preparer.py` rigenera il `prepare` spedito con la R51 **byte per byte**
  (`ce30dd3d…`) e il modulo ENV `ca84ea48…`. Zig 0.13.0, `mipsel-linux-gnu-gcc` 12.2.0.
* Il payload R52 è ricostruito dalla base R50/R51 (`68f2202b…`) più `ptz.delta`
  (`07348da4…`) e coincide con il target dichiarato; due assemblaggi indipendenti
  producono lo stesso archivio, e il preparatore è identico a due ricompilazioni e
  anche con il modulo ENV ricompilato da sorgente.

## Test e limiti

Le prove di questa release sono **tutte offline**: nessuna camera accessibile, nessun
flash scritto. I sei casi di produzione del preparatore sono stati eseguiti come
binario MIPS reale sotto `qemu-mipsel` con `--verify-payload` (payload corretto exit 0;
contenuto, troncato, troppo lungo, symlink e assente exit 71), con la controprova che
il `prepare` della R51 rifiuta il payload R52 uscendo 71.

Le due regole PTZ nuove hanno test host dedicati: `tests/test_video_gate.py`
(28 verifiche: campioni progressivi, bordo inclusivo a 1,5 s, duplicati, fotogrammi
non progressivi, stamp indietro, gap oltre 1,8 s, stallazione) e
`tests/test_ptz_stop_latch.py` (20 verifiche: un solo arresto, errore non sovrascritto,
posizione ignota, ricalibrazione richiesta). **Rimuovendo il patch sorgente R52 entrambi
fallono**, quindi misurano davvero la correzione.

**Limite di qualifica.** Il materiale fornito per la R52 non conteneva alcuna prova su
unità reale. Non viene quindi rivendicato nulla di osservato su camera: né
l'installazione a freddo con questo payload, né il nuovo comportamento PTZ su una unità.
`native/R52-validation.json` lo dichiara esplicitamente.

## Ricostruzione riproducibile

```sh
# 1. asset pubblicati + pacchetto delta R52
curl -LO https://github.com/citroale90/qc5-t23-firmware/releases/download/r51-sd/QC5-R51-SD.zip
rm -rf r51 && unzip -q QC5-R51-SD.zip -d r51          # scheletro del kit completo
# ptz.delta e Q73BOOT.IMG R52 vengono dal pacchetto di aggiornamento R52

# 2. gate di equivalenza: con il payload R51 il builder deve ridare il prepare R51
python3 native/installer/common/build_preparer.py --output gate-r51 \
  --payload <payload R51 68f2202b> --env-template r51/qc5-installer/env-template.ko \
  --zig /path/to/zig-0.13.0/zig
# atteso prepare ce30dd3df73381c6b6a822b2dcc23d64c1e098b4bc07a0283a16d8ba3adade2f

# 3. payload R52 = base R50/R51 + ptz.delta (reconstruct pubblicato nel delta)
# 4. preparatore per il payload R52 (atteso 851b61dd…)
# 5. kit base = scheletro R51 con native.img e Q73BOOT.IMG sostituiti, PACCHETTO.json rigenerato
# 6. assemblaggio
python3 native/installer/common/build_sd_package.py --base-kit base --prepared prepared \
  --output release/QC5-R52-SD --release QC5-7.3.1-R52-SD \
  --validation native/R52-validation.json \
  --checks native/installer/common/DIRECT-EXTRACT-VALIDATION.json
# atteso QC5-R52-SD.zip ab9894d0067795436823ad50e79420fbc203797729417fcc6629bc69dd79caf6
```

## Qualifica sul campo — 21 dicembre 2026

Il kit è stato installato su una **gemella mai toccata** (`QC5_YA_CODE_V82`,
unità `VSTH-279309-JRMGE` / `VE7530579AXSB`, MAC di fabbrica `18:ef:3c:8d:19:a8`)
con la sola estrazione nella radice di una FAT32/MBR e avvio tenendo Reset.
Passaggio da `3.10.14__isvp_pike_1.0__` a `7.3.1-qc5-sd-tiny`.

Prove raccolte sull'unità reale:

* le due letture di backup da 8 MiB salvate dalla camera (`original-1.bin`,
  `original-2.bin`) coincidono fra loro **e** con un dump indipendente della flash
  acquisito via rete prima di ogni scrittura: md5 `3fd19b900d946f090e7a778be98551f9`;
* il PARAM di fabbrica non è cambiato, md5 `2c01c3c1d38a13833678a5e874d5985f` prima
  e dopo, a conferma che BOOT, WWW e PARAM non sono stati scritti;
* il journal U-Boot `Q73LOG.BIN` riporta l'impronta del payload scritto,
  `9f4ff76c…`, cioè il target della release;
* **comportamento PTZ R52 osservato**: la calibrazione di avviamento è partita dopo
  l'apertura della finestra video, non all'accensione, e `QC5_PTZ_COUNTER` ha indicato
  `done=256 requested=256` su entrambi gli assi;
* captura continua: il contatore dei fotogrammi dell codificatore è avanzato da 4123
  a 5568 in pochi secondi, circa 24 fps.

Resta **non** dichiarata l'installazione a freddo ripetuta: qui c'è un solo esemplare,
quindi `cold_factory_install_of_this_payload_physically_repeated` rimane falso.

## English summary

R52 delivers the PTZ readiness change — startup calibration waits for three advancing
encoder samples over at least 1,5 s, a latched fault issues exactly one stop and keeps
its error code with position unknown, and the IR filter stays still while video is
starting or a stop is pending — inside a complete extract-to-SD kit, so a camera still
on factory firmware reaches it with extraction plus Reset and no PC step. The loader is
the R52 loader that pins this payload and matches the previous loaders' first 64 bytes;
the cold preparer was rebuilt for it after re-proving the toolchain reproduces the
shipped R51 binaries byte-for-byte. The R52 build checks recorded above are offline: no camera was accessed and no flash was
written while building the kit. The field observation added on 2026-12-21 is recorded in
`native/R52-validation.json` under `field_qualification`.
