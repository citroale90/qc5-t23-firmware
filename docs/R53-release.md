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

## Cosa non è provato

- Nessun test host copre il ramo nuovo: `tests/daynight_auto_driver.c` non chiama
  `qnc_command`, quindi `tests/test_daynight_auto.py` passa ma non esercita la
  correzione.
- Nessuna camera è stata aggiornata alla R53: il comportamento su hardware non è
  osservato.
- Il preparer del kit completo **non supera il cancello del repository**. Ricostruire
  il binario R52 con la toolchain disponibile qui (Zig 0.15.2, target
  `mipsel-linux-musleabi`, la 0.13.0 pinzata non era disponibile) produce
  `c913b5eb…` contro lo spedito `851b61dd…`. La R52 era stata pubblicata solo dopo
  aver riprovato che la toolchain riproduceva i binari precedenti byte per byte;
  qui quella riproduzione non si ottiene.

Fino a quel riassetto questo artefatto resta una pre-release.

## English summary

R53 makes Day, Night and Auto work without a microSD. Without a card the choice
lasts until reboot and the camera returns to Auto; with a writable card it is
saved. The full-kit payload is reconstructed from the official delta and matches
the published target hash. Two caveats are recorded rather than hidden: no host
test exercises the new branch, and the locally rebuilt cold preparer does not
reproduce the shipped R52 binary byte for byte, which is the gate this repository
requires before a rebuilt preparer is trusted.
