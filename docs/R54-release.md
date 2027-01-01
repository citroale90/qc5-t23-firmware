# R54 · portale e WebUI

Release prodotta fuori da questo repository e importata qui il 1 gennaio 2027 insieme
alla R55. Modifica il portale e cinque risorse della WebUI: la pagina mostra la
versione, lo stato della luce bianca e la modalita confermata dalla camera. Il
pacchetto delta dichiara installazione e WebUI verificate su quattro QC5 standard con
microSD abbinata.

## Identita

| | valore |
|---|---|
| base | `ea041c5d…` (payload R53) |
| target | `baebefec6aead323ab7de5ff137c74da4c802d64ba5716098652f523d8bbe0ba` |
| caricatore | `7fc9f649d474b2d1981e40b7f232d873c9f1b5ee8ca0ed94396c1f5fdb5c8adb` |
| delta | `web.delta`, 1.330.688 byte, consumato per intero |
| impronta runtime | `md5(payload[0x4b8000:0x750000]) = 3604de322382b571482fafc949d680a6` |

La payload non era nel repository: ricostruita dalla payload R53 con la funzione
`reconstruct()` del pacchetto ufficiale. Il digest ricostruito coincide con
`target_sha256` del manifest, ed e lo stesso che il pacchetto R55 dichiara come propria
base. Il caricatore R54 e inoltre quello che `aggiorna_qc5.py` della R55 fissa come
ricevuta: le due release si confermano a vicenda.

## Perche la sorgente non e nel repository

`Web-R54.patch` e conservata integralmente in `native/patches/`. Nove dei dieci file
che tocca si applicano al repository senza fuzz, su percorsi verificati dal contesto:
i cinque sorgenti C finiscono sotto `native/media/native-integrated/`, mentre le
risorse WebUI si distribuiscono fra `web/` e `native/web/` (`index.html` e `motion.js`
corrispondono a `native/web`, `media.js` a `web`, `record.js` a `native/web`).

Il decimo file, `usr/share/qc5/www/live.html`, **non si applica**: nessuna delle due
copie del repository combacia con il contesto della patch e la riga aggiunta non risulta
gia presente. Il repository pubblico non e l'albero dell'area di build, e preferibile
dirlo che importare a meta e far credere che l'albero costruisca la R54.

## Come verificare su una camera

`uname -r` vale `7.3.1-qc5-sd-tiny` per tutte le release native, quindi non distingue
niente. L'impronta si legge dalla flash:

```
md5sum /dev/mtd0ro     # R54: 3604de322382b571482fafc949d680a6
```

Al momento dell'import nessuna camera in rete portava la R54: le quattro unita che c'erano
sono gia passate alla R55.

## Cosa non e provato

Nessuna osservazione diretta della R54 su hardware qui, nessuna parita sorgente
(`live.html`), e la payload non tocca i pin generati del repository:
`native/installer/release.generated.h` resta il registro dell'ultimo kit qualificato dal
repository. Dettagli in `native/R54-validation.json`.
