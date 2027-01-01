#!/usr/bin/env python3
"""Ricostruisce la payload completa di una QC5 applicando un delta ufficiale.

Usa la funzione `reconstruct()` del pacchetto delta stesso, non una reimplementazione:
se il delta ufficiale cambia semantica, questo strumento la segue.

  qc5-ricostruisci.py --base native-R53.img --kit staging/R54/QC5-R54-SD --out native-R54.img

Stampa le somme di controllo e l'impronta della regione runtime
(payload[0x4b8000 : 0x750000]), che è ciò che una camera installata espone come
/dev/mtd0ro: coincide con l'md5 letto in flash e serve a confermare la release.
"""
import argparse
import hashlib
import importlib.util
import json
import sys
from pathlib import Path

RUNTIME_OFF = 0x4b8000
RUNTIME_LEN = 0x298000


def load_reconstruct(kit):
    script = Path(kit) / 'aggiorna_qc5.py'
    spec = importlib.util.spec_from_file_location('qc5aggiorna_' + str(abs(hash(str(kit)))), script)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    if not hasattr(mod, 'reconstruct'):
        raise SystemExit('%s non espone reconstruct()' % script)
    return mod.reconstruct


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--base', required=True, help='payload della release di partenza')
    p.add_argument('--kit', required=True, help='cartella del pacchetto delta estratto')
    p.add_argument('--out', required=True)
    a = p.parse_args()

    kit = Path(a.kit)
    manifest = json.loads((kit / 'qc5-installer' / 'manifest.json').read_text())
    deltas = sorted((kit / 'qc5-installer').glob('*.delta'))
    if len(deltas) != 1:
        raise SystemExit('mi aspetto un solo .delta in qc5-installer, trovati %d' % len(deltas))
    base = Path(a.base).read_bytes()
    delta = deltas[0].read_bytes()

    print('release  :', manifest.get('release'))
    print('richiede :', manifest.get('requires'))
    print('delta    : %s (%d byte)' % (deltas[0].name, len(delta)))
    print('base     : %s  sha256 %s' % (a.base, hashlib.sha256(base).hexdigest()[:16]))
    print('base attesa dal manifest: %s' % manifest['base_sha256'][:16])

    reconstruct = load_reconstruct(kit)
    payload = reconstruct(base, delta, manifest)
    got = hashlib.sha256(payload).hexdigest()

    ok_len = len(payload) == 0x750000
    ok_sha = got == manifest['target_sha256']
    reserved = payload[0x4b0000:0x4b8000]
    print('--- risultato ---')
    print('lunghezza   : %d  %s' % (len(payload), 'ok' if ok_len else 'DIVERSA da 0x750000'))
    print('sha256      : %s' % got)
    print('target atteso: %s  %s' % (manifest['target_sha256'], 'COINCIDE' if ok_sha else 'DIVERGE'))
    print('area riservata 0x4b0000..0x4b8000 tutta 0xff:', reserved == b'\xff' * len(reserved))
    tail = payload[RUNTIME_OFF:RUNTIME_OFF + RUNTIME_LEN]
    print('impronta runtime (md5 di payload[0x4b8000:0x750000]): %s' % hashlib.md5(tail).hexdigest())
    if not (ok_len and ok_sha):
        raise SystemExit('ricostruzione non verificata')
    Path(a.out).write_bytes(payload)
    print('scritto %s' % a.out)
    return 0


if __name__ == '__main__':
    sys.exit(main())
