# Firmware locale VeePai QC5 T23

Il progetto riguarda la **QC5_YA_CODE_V82** con Ingenic T23, GC1084,
AIC8800DC USB e flash NOR da 8 MiB. La versione nativa installata e
collaudata è **QC5 Linux 7.3.1 R52**, del 21 dicembre 2026. La **R53**, del 22 dicembre 2026, è pubblicata come pre-release.

[Kit R53 (pre-release)](https://github.com/citroale90/qc5-t23-firmware/releases/tag/r53-sd) · [Nota R53](R53-release.md) · [Verifiche R53](../native/R53-validation.json)

[Scarica il kit SD R52](https://github.com/citroale90/qc5-t23-firmware/releases/tag/r52-sd) · [Guida e verifiche](R52-release.md)

La R52 calibra la testa solo dopo un flusso video stabile: attende tre
campioni progressivi del codificatore su almeno 1,5 secondi e, in caso di
errore del contatore, invia un solo arresto mantenendo la posizione ignota
finché non richiedi una nuova calibrazione. Il filtro IR non si muove mentre
il video parte o con un arresto in sospeso. Il pacchetto è di nuovo completo
estraibile: una gemella ancora con il firmware di fabbrica si installa
estrarre lo ZIP nella radice della SD e accendendo con Reset, senza PC.
Con una QC5 già nativa (R44–R51) si usa `aggiorna_qc5.py` con la SD e il
backup della stessa unità e si accende senza Reset.

In **Registrazioni → Impostazioni registrazione** scegli la modalità e la
destinazione. Puoi sfogliare cartelle Samba e FTP, riprodurre i filmati ed
eliminare una selezione o l'intero archivio con conferma. La microSD serve
anche per inviare i nuovi segmenti completati al server.

Il caricatore è quello R52 che fissa questo payload e il preparatore è stato
ricompilato dopo aver dimostrato che il toolchain ricrea byte per byte i binari
spediti con la R51. Tutte le verifiche della R52 sono offline: nessuna camera
accesa e nessun flash scritto, e non viene rivendicato nulla osservato su unità reale.

## Versioni precedenti

La R51 conteneva lo stesso firmware della R50 in un pacchetto completo
estraibile, il primo dopo il delta R50: una gemella originale si installava
con la sola estrazione e Reset.
[Kit SD R51](https://github.com/citroale90/qc5-t23-firmware/releases/tag/r51-sd) · [Guida](R51-release.md)

La R50 è un delta: ricostruisce la nuova immagine a partire dai blocchi della
R49 presenti sulla scheda, quindi richiede una QC5 già nativa in R49 e non è
adatto alla prima installazione su firmware di fabbrica.
[Aggiornamento R49 → R50](https://github.com/citroale90/qc5-t23-firmware/releases/tag/r50-sd) · [Guida](R50-release.md)

La R49 corregge il passaggio Notte → Auto: verifica subito la luce con IR
spenti e torna a Giorno quando la luce è sufficiente. Al buio rimane in Notte.
Le soglie sono allineate all'esposizione a 1/50 s; qualità immagine e kernel
restano invariati. [Pacchetto aggiornato](https://github.com/citroale90/qc5-t23-firmware/releases/tag/r49-sd).

La R48 aggiunge **Sistema → Nome della telecamera → Salva nome**. Il nome
resta nella flash, insieme al profilo Wi-Fi, anche senza SD e dopo il riavvio.
Campo vuoto: nome automatico univoco dal MAC. Un config.txt vecchio sulla SD
non sovrascrive il nome scelto nella WebUI. Kernel, video, audio e calibrazione
PTZ sono invariati rispetto alla R47. [Pacchetto SD completo](https://github.com/citroale90/qc5-t23-firmware/releases/tag/r48-sd).

R43 conserva nella flash le credenziali Wi-Fi e la chiave del server SSH,
senza dipendere dalla SD. La chiave già conosciuta dal client rimane la
stessa, con due copie verificate. Un riavvio normale ha riconfermato
Wi-Fi senza QR, identità SSH, WebUI e video/audio 1280×720. Il caricamento
della chiave senza driver SD è stato provato in un avvio temporaneo in RAM.
La SD serve ancora per le registrazioni locali e le funzioni basate su file.

I sorgenti nativi sono in [`native/`](../native/README.md), con avvio,
persistenza, installatore/ripristino, correzione dell'interfono e WebUI
effettivamente impiegata. Il builder principale conserva la precedente
linea **R4g5b-i18n1 / Linux 3.10**: i suoi pacchetti non installano R44.
L'esportazione nativa non è ancora una build completa riproducibile da un
clone del repository; gli ingressi mancanti sono documentati.

La WebUI offre italiano e inglese, video locale con audio e interfono,
controllo PTZ, luce bianca e IR, registrazione SD e configurazione Wi-Fi
tramite hotspot. La sezione Home Assistant genera il pacchetto dei comandi
e lo YAML della scheda. Dopo aver importato il pacchetto, incolla lo YAML in
**Aggiungi scheda → Manuale** per controllare la camera dalla dashboard.
Il flusso RTSP si configura in Generic Camera.

Per generare la WebUI esegui `python3 build.py`. Per assemblare il
pacchetto da SD servono le immagini locali elencate nella
[guida alla build](build.md). I dump includono i dati privati della singola
camera e vanno conservati fuori dal repository.

[README in English](../README.md) · [Attribuzioni](../NOTICE.md)

La WebUI è open source. Il firmware completo non è ancora interamente
open source: rimangono firmware binari del Wi-Fi, U-Boot originale e
verifiche di provenienza/licenza su alcuni ingressi dei driver. I backup,
le credenziali, le chiavi e i pacchetti specifici di una camera non sono
pubblicati. Dettagli in [stato open source](open-source-status.md).

## Aggiornamento R44

R44 installa le correzioni del driver Linux Wi-Fi e della gestione SSH.
I sorgenti dei 16 moduli Linux sono identificati nel [catalogo](../native/drivers/R44-driver-catalog.json):
nove specifici della camera/radio e sette standard del kernel. Il firmware
interno della radio rimane identico. Kernel, WebUI e programma audio/video
restano quelli collaudati. La [verifica R44](../native/R44-validation.json)
registra Wi-Fi senza QR, stessa identità SSH, flusso audio/video e riavvio normale.
Il pacchetto di aggiornamento e ripristino della singola camera resta privato;
non è un installatore universale per unità vergini.
