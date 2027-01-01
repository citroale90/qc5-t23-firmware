# R55 · trasporto RTSP robusto

La diretta RTSP tollera brevi arresti della trasmissione TCP e mantiene un solo lettore
RTSP alla volta. Il kit completo installa anche il contenuto della R54, quindi rispetto
alla R53 entrano le correzioni del portale e della WebUI.

## Identita della release

| | valore |
|---|---|
| base | `baebefec…` (payload R54) |
| payload | `77cfdec89291bbc20a52b26b6d72bfc95282b1e59024747cf8dd17c987d42100` |
| caricatore | `40c5e833a5caa1b4243b312080fd92b9e31eb37ea35b57e80c20088a73d12145` |
| delta | `rtsp.delta`, 1.449.472 byte, consumato per intero |
| impronta runtime | `md5(payload[0x4b8000:0x750000]) = f91fbb1966ad311a9fb44bc0a1401e60` |
| kit | `QC5-R55-completo.zip`, 6.677.873 byte, sha256 `d38e2070fd8d13583f9a45ba58f93f1d857ad7206a62c084c8566f6695ad8645` |

## La prova che conta: quattro camera reali

La payload e stata ricostruita a catena (R53 + `web.delta` + `rtsp.delta`) con la
funzione `reconstruct()` dei pacchetti ufficiali, non con una reimplementazione.
L'impronta della regione runtime che ne risulta, `f91fbb1966ad311a9fb44bc0a1401e60`,
**coincide con l'md5 letto su `/dev/mtd0ro` di quattro camera in rete**: `192.168.4.65`,
`192.168.4.111`, `192.168.4.165`, `192.168.4.168`. Il layout nativo espone quella
regione per intero (mtd0 a offset `0x4f8000`, 0x298000 byte), quindi la payload
ricostruita qui coincide byte per byte con cio che gira su quattro unita reali.

Altri controlli: caricatore R55 con primi 64 byte identici al R53 (nessuna modifica ENV
necessaria), `env-template.ko` invariato, area riservata `0xff`, `CHECKSUMS.sha256`
verificato integralmente prima e dopo l'estrazione dello ZIP.

## Il kit a freddo e il suo preparer

Il repository non conteneva un `prepare` per questa payload: quello del kit R53 e pinato
alla R53 e la rifiuterebbe con exit 71. Ricostruito qui con Zig 0.15.2 su target
`mipsel-linux-musleabi`: `0b5dbb11…`, 86224 byte, contiene il digest R55 in due punti
(`0xf07` e `0x1334`), nessun digest R53 o R54, nessun percorso MTD scrivibile.

Due fatti misurati, entrambi nel verbolo:

- il binario e **identico byte per byte al preparer del kit R53**, che ha eseguito due
  installazioni reali con esito verificato, salvo i 64 byte delle due occorrenze del pin;
- il **cancello del repository resta insoddisfatto**: ricostruendo il preparer R52 dalla
  sorgente del tag `r52-sd` con questa toolchain si ottiene `c913b5eb…`, non lo spedito
  `851b61dd…` (79368 byte). Serve la Zig 0.13.0 pinzata nel repository.

## Assemblatore validato a ritroso

Il kit e assemblato da `tools/qc5_completo.py`, e la payload e ricostruita da
`tools/qc5_ricostruisci.py`. Validato
a ritroso: partendo dal kit R52 e dai materiali R53 reproduce il kit R53 pubblicato con
**20 file byte-identici su 24 comuni**, inclusi `run.sh`, `qc5-run`, `manifest.json`,
`PACCHETTO.json` e tutti i binari; differiscono solo i testi scritti a mano. La prova ha
corretto tre difetti dell'assemblatore prima di toccare la R55, e la copia del repository
e stata rieseguita: produce `run.sh`, `qc5-run`, `manifest.json` e `PACCHETTO.json`
identici a quelli del kit pubblicato.

Le guardie ora sono automatiche: **le due righe che verificano il preparer in `run.sh`
(36 e 64) sono riscritte dallo stesso valore e un controllo finale lo pretende** — il
difetto che il 23 dicembre costo un avvio su camera vergine. Analogo controllo su
`qc5-run`, che deve incorporare l'md5 del `run.sh` definitivo, e rimozione dei verboli
della release precedente ereditati dal template.

## Cosa non e provato

- Nessuna installazione a freddo di questo kit: le quattro camera in rete sono alla R55
  dal percorso delta, quindi la via "da zero" non e stata percorsa fisicamente.
- Il preparer non e stato eseguito su camera per questo payload.
- Nessun test host copre il comportamento RTSP introdotto dalla R55.
- Parita sorgente non raggiunta: `RTSP-R55.patch` si applica per un file su due, perche
  l'altro richiede la R54 gia applicata, e la R54 non si applica per `live.html`.
- Il preparatore delta della R55 esige sulla scheda la ricevuta della R54: una camera
  installata a freddo con questo kit non ce l'ha.
- Varianti escluse: kit per QC5 standard. Non usare sulla `.75` ne sulla `.190`, ne sulle
  varianti NET75 o con avvio da seconda immagine interna.

## R55 in short

R55 makes the RTSP stream survive short TCP stalls and keeps a single RTSP reader. The
full kit installs R55 content including the R54 portal and WebUI changes. The payload was
rebuilt offline from the official deltas with each package's own `reconstruct()`, and the
runtime region of the result matches `/dev/mtd0ro` of four cameras already running R55 —
which is the strongest evidence in this record and why R55 is the reference release. The
cold kit ships a preparer rebuilt here with Zig 0.15.2: byte-identical to the field-proven
R53 preparer apart from the two 32-byte payload-pin occurrences, but the repository's own
gate (reproducing the shipped R52 binary, which needs the pinned Zig 0.13.0) is still unmet.
Promotion was decided with that gate open, so two items stay declared rather than buried: no
cold install of this kit has been performed yet, no host test covers the new RTSP behaviour,
and the repository does not yet mirror the build-area tree — `Web-R54.patch` applies to nine
of its ten files and `live.html` does not match either copy in the repo.
