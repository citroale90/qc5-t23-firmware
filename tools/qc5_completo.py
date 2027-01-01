#!/usr/bin/env python3
"""Assembla un kit QC5 "completo" (installazione a freddo) a partire dal kit completo
della release precedente piu i pezzi della nuova release.

  qc5-completo.py --template staging/QC5-R52-SD --payload native-R53.img \
      --loader Q73BOOT.IMG --prepare prepare --delta ir.delta \
      --manifest manifest.json --scripts-dir QC5-R53-SD --out kit-R53

Cosa rigenera, e perche:
  * `run.sh` riporta cinque pin sha256 e il preparer viene verificato DUE volte
    (dalla scheda e dopo la copia in RAM). Il difetto che costo un avvio su una camera
    vergine fu proprio aggiornare una sola delle due righe: qui le due righe sono
    riscritte dallo stesso valore e il controllo finale lo pretende.
  * `qc5-run` incorpora l'md5 di `busybox` e di `run.sh`: va rigenerato DOPO aver
    scritto il `run.sh` definitivo, altrimenti la camera rifiuta la scheda.
  * `PACCHETTO.json` e `qc5-installer/manifest.json` vengono dal pacchetto delta,
    come nel kit R53 pubblicato.
  * `CHECKSUMS.sha256` e ricalcolato su tutti i file del kit.
I testi (LEGGIMI, AVVIO-RAPIDO, RIPRISTINO, NOTICE, avvertenze sulla variante) restano
un passaggio manuale: lo script li porta dal template e li segnala come "da rivedere".
"""
import argparse
import hashlib
import json
import re
import shutil
import sys
from pathlib import Path


def sha256(b):
    return hashlib.sha256(b).hexdigest()


def md5(b):
    return hashlib.md5(b).hexdigest()


def render_run(text, pins):
    """Sostituisce i pin nelle righe `check ... <hash>` senza toccare il resto."""
    rules = [
        (r'^check "\$B" [0-9a-f]{64}$', pins['busybox']),
        (r'^check "\$P/prepare" [0-9a-f]{64}$', pins['prepare']),
        (r'^check "\$RAM/prepare" [0-9a-f]{64}$', pins['prepare']),
        (r'^check "\$P/env-template\.ko" [0-9a-f]{64}$', pins['env']),
        (r'^check "\$P/Q73BOOT\.IMG" [0-9a-f]{64}$', pins['loader']),
        (r'^  check "/proc/\$ancestor/exe" [0-9a-f]{64}$', pins['tfupgrade']),
    ]
    out, hits = [], {r[0]: 0 for r in rules}
    for line in text.split('\n'):
        for pattern, value in rules:
            if re.match(pattern, line):
                key, _, _ = line.strip().partition(' ')
                line = re.sub(r'[0-9a-f]{64}$', value, line)
                hits[pattern] += 1
                break
        out.append(line)
    missing = [p for p, n in hits.items() if n == 0]
    if missing:
        raise SystemExit('righe di pin non trovate in run.sh: %s' % missing)
    return '\n'.join(out), hits


def render_qc5run(text, busybox_md5, run_md5):
    """Riscrive i pin md5 agganciandoli al file che `qc5-run` sta hashando.

    Il file contiene quattro coppie `md5sum <percorso>` / `[ "${value%% *}" = <md5> ]`:
    due per busybox (scheda e RAM) e due per run.sh. Ancorarsi al percorso evita di
    indovinare quali righe seguono quali, che e stato il mio errore precedente.
    """
    pair = re.compile(r'(md5sum "\$(?:P|RAM)/([^"]+)"\)\s*\|\|\s*exit 1\n'
                      r'\[ "\$\{value%% \*\}" = )([0-9a-f]{32})( \] \|\| exit 1)')
    seen = {'busybox': 0, 'run.sh': 0}

    def repl(m):
        target = m.group(2)
        if target == 'busybox':
            seen['busybox'] += 1
            value = busybox_md5
        elif target == 'run.sh':
            seen['run.sh'] += 1
            value = run_md5
        else:
            raise SystemExit('qc5-run: hash inatteso per %s' % target)
        # gruppo 3 = vecchio hash (scartato), gruppo 4 = coda della riga
        return m.group(1) + value + m.group(4)

    new, n = pair.subn(repl, text)
    if seen != {'busybox': 2, 'run.sh': 2} or n != 4:
        raise SystemExit('qc5-run: sostituzioni inattese %s (totali %d)' % (seen, n))
    return new


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--template', required=True, help='kit completo della release precedente')
    p.add_argument('--payload', required=True)
    p.add_argument('--loader', required=True)
    p.add_argument('--prepare', required=True)
    p.add_argument('--env-template')
    p.add_argument('--delta', required=True)
    p.add_argument('--manifest', required=True, help='manifest.json del pacchetto delta')
    p.add_argument('--scripts-dir', required=True, help='cartella del pacchetto delta')
    p.add_argument('--pins-json', required=True, help='factory-entry-pins.json del repo')
    p.add_argument('--out', required=True)
    p.add_argument('--force-release', help='nome release da scrivere nei file generati')
    p.add_argument('--patches', nargs='*', default=[],
                   help='file .patch di QUESTA release da includere nel kit')
    p.add_argument('--drop', nargs='*', default=[],
                   help='file ereditati dal template da rimuovere (verboli della release precedente)')
    p.add_argument('--toolchain', help='testo da mettere in preparer-build.json su come è nato il prepare')
    a = p.parse_args()

    template, out = Path(a.template), Path(a.out)
    if out.exists():
        raise SystemExit('%s esiste gia: non sovrascrivo' % out)
    manifest = json.loads(Path(a.manifest).read_text())
    release = a.force_release or manifest['release']
    pins_json = json.loads(Path(a.pins_json).read_text())

    shutil.copytree(template, out)
    kit = out / 'qc5-installer'

    shutil.copyfile(a.payload, kit / 'native.img')
    shutil.copyfile(a.loader, kit / 'Q73BOOT.IMG')
    shutil.copyfile(a.prepare, kit / 'prepare')
    if a.env_template:
        shutil.copyfile(a.env_template, kit / 'env-template.ko')
    shutil.copyfile(a.delta, kit / Path(a.delta).name)
    shutil.copyfile(a.manifest, kit / 'manifest.json')
    pkg = Path(a.manifest).parent.parent / 'PACCHETTO.json'
    if pkg.exists():
        shutil.copyfile(pkg, out / 'PACCHETTO.json')
    for name in ('aggiorna_qc5.py', 'sd_support.py'):
        src = Path(a.scripts_dir) / name
        if src.exists():
            shutil.copyfile(src, out / name)
    for patch in a.patches:
        shutil.copyfile(patch, out / Path(patch).name)
    for name in a.drop:
        victim = out / name
        if victim.exists():
            victim.unlink()

    # preparer-build.json: il report del preparer deve descrivere il binario appena
    # copiato, non quello della release portata dal template.
    toolchain = json.loads(a.toolchain) if a.toolchain else None
    report = {
        'compiled': True,
        'camera_accessed': False,
        'SD_accessed': False,
        'production_preparer_readonly': True,
        'native_image_sha256': sha256((kit / 'native.img').read_bytes()),
        'readonly_payload_verification_mode': True,
        'files': {
            'prepare': sha256((kit / 'prepare').read_bytes()),
            'env-template.ko': sha256((kit / 'env-template.ko').read_bytes()),
        },
    }
    if toolchain:
        report['rebuilt_locally'] = toolchain
    (kit / 'preparer-build.json').write_text(json.dumps(report, indent=2) + '\n')

    pins = {
        'busybox': sha256((kit / 'busybox').read_bytes()),
        'prepare': sha256((kit / 'prepare').read_bytes()),
        'env': sha256((kit / 'env-template.ko').read_bytes()),
        'loader': sha256((kit / 'Q73BOOT.IMG').read_bytes()),
        'tfupgrade': pins_json['TFUPGRADE_SHA'],
    }
    run_path = kit / 'run.sh'
    text, hits = render_run(run_path.read_text(), pins)
    run_path.write_text(text)

    qc5run = out / 'qc5-run'
    qc5run.write_text(render_qc5run(qc5run.read_text(),
                                    md5((kit / 'busybox').read_bytes()),
                                    md5(run_path.read_bytes())))

    # CHECKSUMS su tutto il kit, escluso se stesso
    files = sorted(x for x in out.rglob('*') if x.is_file() and x.name != 'CHECKSUMS.sha256')
    (out / 'CHECKSUMS.sha256').write_text(
        ''.join('%s  %s\n' % (sha256(x.read_bytes()), x.relative_to(out)) for x in files))

    # --- controlli: fallire qui costa niente, sulla camera costa un riavvio ---
    errors = []
    run_text = run_path.read_text()
    prep_lines = re.findall(r'check "\$(?:P|RAM)/prepare" ([0-9a-f]{64})', run_text)
    if len(prep_lines) != 2 or len(set(prep_lines)) != 1:
        errors.append('le due verifiche del preparer non coincidono: %s' % prep_lines)
    for name, want in [('prepare', pins['prepare']), ('Q73BOOT.IMG', pins['loader']),
                       ('env-template.ko', pins['env']), ('busybox', pins['busybox'])]:
        if sha256((kit / name).read_bytes()) != want:
            errors.append('%s non corrisponde al pin' % name)
    if sha256((kit / 'native.img').read_bytes()) != manifest['target_sha256']:
        errors.append('native.img non coincide con target_sha256 del manifest')
    if len((kit / 'native.img').read_bytes()) != 0x750000:
        errors.append('native.img non e 0x750000 byte')
    for line in (out / 'CHECKSUMS.sha256').read_text().splitlines():
        want, _, rel = line.partition('  ')
        if sha256((out / rel).read_bytes()) != want:
            errors.append('CHECKSUMS diverge per %s' % rel)
    if not list(out.glob('system.bin*')):
        errors.append('manca il file di avvio di fabbrica (trigger)')
    if (kit / 'AZIONE.txt').read_text().strip() != 'INSTALLA':
        errors.append('AZIONE.txt non dice INSTALLA')

    print('release : %s' % release)
    print('kit     : %s' % out)
    print('pin     : prepare=%s… loader=%s… busybox=%s… env=%s…'
          % (pins['prepare'][:12], pins['loader'][:12], pins['busybox'][:12], pins['env'][:12]))
    print('righe pin riscritte in run.sh:', sum(hits.values()))
    print('file nel kit:', len(files))
    if errors:
        print('\nCONTROLLI FALLITI:')
        for e in errors:
            print('  -', e)
        return 1
    print('controlli: tutti passati (doppio pin preparer, hash incrociati, trigger, CHECKSUMS)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
