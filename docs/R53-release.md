# QC5 R53 · Pre-release · Giorno, Notte e Automatico anche senza microSD

QC5_YA_CODE_V82 · Ingenic T23DL · sensore GC1084 · Wi-Fi USB AIC8800DC · NOR 8 MiB

## Cosa cambia

Il filtro ottico si comanda anche senza microSD inserita. Senza scheda la scelta
di Giorno, Notte o Automatico vale fino al riavvio e la camera riparte in
Automatico; con scheda scrivibile la preferenza viene salvata. La correzione è
in `native-services/settings-http.h`: quando la scheda non è montata il comando
viene applicato direttamente e lo stato precedente della scheda viene dimenticato,
così una scheda inserita dopo viene riapplicata. Con scheda montata resta la
semantica salva-prima-di-confermare, errore compreso.

Restano invariate la calibrazione PTZ rimandata al video stabile, introdotta con
la R52, e le registrazioni, che la microSD la pretendono.

## Payload

Il kit completo pubblica la payload **`ea041c5d6a84f4325a152b753f3eb6387ed5345141ba4e802401de22113335df`**,
ricostruita dal delta ufficiale: base R52 `9f4ff76c…` più `ir.delta`, secondo i
blocchi dichiarati nel manifest. La somma dei blocchi che consumano il delta
coincide esattamente con la dimensione di `ir.delta`, quindi la ricostruzione non
è un'ipotesi: è verificata contro l'hash di destinazione pubblicato.

Il caricatore è `5cec36916c57e4c61f6c104f0427ed389b2d4e4f90674d253806a6873c38e006`:
stessa lunghezza e primi 64 byte identici al caricatore R52, quindi la politica di
avvio esistente lo accetta senza toccare l'ENV.

## Due percorsi

**Camera di fabbrica (gemella vergine).** Estrai il contenuto del kit nella radice
di una FAT32 con MBR, cluster tra 8 e 64 KiB, e avvisa: il file di avvio contiene
punto e virgola, quindi estrai da Linux, non da macOS o Windows. Camera spenta,
scheda dentro, alimentazione tenendo Reset per circa tre secondi, poi almeno 15
minuti senza toccare nulla.

**Camera già alla R52.** Serve la sua scheda con il suo backup. Dal computer
`python3 aggiorna_qc5.py --sd PERCORSO_SD --check`, poi senza `--check` confermando
con `R53`, e si accende **senza Reset**.

Attenzione a un dettaglio che fa perdere tempo: dalla R53 il controllo **rifiuta**
una scheda in cui è presente il file di avvio di fabbrica `system.bin;sh…`, mentre
la R52 lo rimuoveva in silenzio. L'installazione a freddo non lo cancella, quindi
una scheda usata per un'installazione a freddo va ripulita prima di usare il
percorso delta. Misurato su una copia fedele della scheda di una camera reale alla
R52: con il trigger presente il controllo rifiuta, senza il trigger passa.

## Prove sul campo — 23 dicembre 2026

**Installazione a freddo su una gemella vergine** (`VE7530569MMFO`, MAC
`18:ef:3c:6d:59:75`). Il runtime in flash è `d1a66b6f…`, identico alla regione
runtime della capsula R53, mentre la R52 vale `262a5db7…`: la release installata
quindi è nota dal contenuto, non dedotta dal kernel, che è lo stesso stringa in
entrambe. Le due letture di backup da 8 MiB coincidono tra loro (`4772f1f5…`) e il
PARAM registrato nel backup è identico al PARAM ancora vivo in flash
(`3940d55f…`), che per progettazione non viene mai scritto. `prepare.log` riporta
`QC5_UNIT_PAIR_PREPARED independent_reads=2 no_flash_writes=1`.

**Aggiornamento R52 → R53 con il percorso delta** (`VSTH-279309-JRMGE`). La
ricevuta `Q73LOG.BIN` contiene il digest `ea041c5d…`, cioè il payload scritto. Il
PARAM di fabbrica è rimasto `2c01c3c1…` prima e dopo, e **la chiave SSH persistente
non è stata sovrascritta**: le banche riservate di `qc5-wifi-config` e
`qc5-ssh-key` sopravvivono alla riscrittura della capsula. Video continuo a ~25 fps
su entrambe, `rtsp-state` pronto.

Una terza unità, la reference `VE9517658BFZN` senza motore PTZ, risultava già in
esecuzione alla R53 prima di queste prove.

Due dettagli operativi emessi dalle prove. Il primo: `uname -r` **non distingue le
release**, tutte `7.3.1-qc5-sd-tiny`; l'identificazione passa dalla ricevuta o
dall'md5 del runtime. Il secondo: il kit **non porta credenziali Wi-Fi in radice**,
quindi una camera vergine parte in hotspot e va configurata a mano. È la scelta
dichiarata del completo R52, ma conviene saperlo prima.

## Difetto trovato e corretto nel kit completo

Il primo tentativo su una camera vergine si è fermato con
`QC5_INSTALLER_FAILED_HASH_MISMATCH` e `qc5-backups` vuoto. La causa era nel kit:
`run.sh` verifica lo stesso preparer due volte, dalla scheda (riga 36) e dopo la
copia in RAM (riga 64), e l'assemblaggio aveva aggiornato solo la prima, lasciando
in riga 64 l'hash del preparer R52. Il fallimento è avvenuto **prima di qualsiasi
scrittura in flash**, quindi la camera è rimasta di fabbrica senza danni.
Riassemblato e ripubblicato: `QC5-R53-completo.zip` sha256
`3d4ebc2c83c4fce17cf5e72e6bf724ce48701aa5cc594f3b3c5359981e89d7ef`.

## Difetto di contabilità nel repository, corretto il 23 dicembre

Pubblicare la R53 aveva aggiornato `native/installer/release.generated.h` e
`native/installer/common/release.generated.h` alla payload `ea041c5d…`, ma quei due
file sono **generate**: `build_preparer.py` li riscrive da `--payload` a ogni build,
quindi la copia committata è il registro dell'ultimo kit qualificato dal repository,
non un input. Tre voci di manifest ne pinano i byte (`native/SOURCE-MANIFEST.json`
due volte, `native/installer/common/SOURCE-MANIFEST.json` una) e la stessa voce di
`settings-http.h`, il vero sorgente della correzione R53, non era stata aggiornata.
Risultato: la suite di `main` segnava 5 guasti e il kit R52 descritto in `common/`
dichiarava una payload diversa da quella pinata nel suo file.

Corretto riportando i due pin al contenuto R52 (`07fe6d78…`), registrando la patch
R53 nel manifest con `deployed_release: QC5-7.3.1-R53` e aggiungendo
`tests/test_native_r53_full_package.py`, che asserisce la R53 **dal proprio record**
come già fa il test della R51. La regola è ora scritta in `native/SOURCE-MANIFEST.json`
e in `native/R53-validation.json`: il digest autoritativo della R53 è quello del
record, non un file generato. Il nuovo test è stato verificato per mutazione — cinque
manomissioni distinte fanno fallire ciascuna un solo controllo: il vecchio hash nel
manifest, il pin R53 rimesso nei file generati, un segnaposto diverso alla riga 64 di
`run.sh.in`, una ricevuta delta con payload errato, l'hash del preparer tolto dal record.

`native/installer/common/run.sh.in` verifica il preparer due volte, alle righe 36 e
64, e usa **lo stesso** segnaposto `@PREPARE_SHA@`: il template del repository non può
produrre la divergenza che ha bloccato la camera vergine, che nasce da un assemblaggio
esterno del kit. Il test lo rende esplicito.

## Cosa non è provato

- Nessun test host copre il ramo introdotto dalla R53: `tests/daynight_auto_driver.c`
  non chiama `qnc_command`, quindi `tests/test_daynight_auto.py` passa ma non
  esercita la correzione.
- Il comportamento del filtro ottico senza microSD non è stato collaudato: le prove
  hanno confermato installazione, identità, video e rete, non i tre comandi
  Giorno/Notte/Auto a scheda rimossa.
- Il preparer ricostruito ha eseguito due installazioni reali con esito verificato,
  ma **non riproduce byte per byte** il binario qualificato: ricostruendo il R52 con
  la toolchain disponibile (Zig 0.15.2, `mipsel-linux-musleabi`) si ottiene
  `c913b5eb…` contro lo spedito `851b61dd…`. Questo repository richiede quella
  riproduzione prima di fidarsi di un ricostruito, quindi la release resta
  pre-release finché non si usa il binario della propria area di build.


## English summary

R53 makes Day, Night and Auto work without a microSD: without a card the choice
lasts until reboot and the camera returns to Auto, while a writable card persists
it. The full-kit payload is reconstructed from the official delta and matches the
published target hash `ea041c5d…`.

Field evidence from 2026-12-23 covers a cold install on an untouched twin
(`VE7530569MMFO`), an R52 to R53 delta update (`VSTH-279309-JRMGE`), and a
reference unit already running R53. The factory PARAM is unchanged in both paths,
the persistent SSH host key survives the capsule rewrite, and capture stays
continuous at about 25 fps. The cold install also proved the locally rebuilt
preparer behaves correctly: its two independent 8 MiB reads agree with each other
and its recorded PARAM matches the PARAM still in flash.

Two caveats remain, and they are why this is still a pre-release. No host test
exercises the new branch, and the rebuilt cold preparer does not reproduce the
shipped R52 binary byte for byte (`c913b5eb…` against `851b61dd…`), which is the
gate this repository sets before a rebuilt preparer is trusted. The kit also
carries no root `config.txt`, so a factory camera starts in hotspot mode and needs
one manual provisioning step.

Publishing R53 had also moved the two generated `release.generated.h` pins to the
R53 payload, which broke three manifest pins and left the R52 kit record claiming a
payload its own file no longer matched, so `main` reported five failures. Those
generated files are a build record, regenerated from `--payload`, so they are back
at the R52 content, the R53 source change is now recorded in
`native/SOURCE-MANIFEST.json` as `QC5-7.3.1-R53`, and
`tests/test_native_r53_full_package.py` asserts R53 from its own record instead of
the working tree — the rule R52 already set when R51 broke. Each guard was checked
by mutation.
