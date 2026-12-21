#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Prepare a unit-bound SD update for a camera already running native QC5.

PC filesystem operations only. The camera installer validates the actual
BOOT/WWW/PARAM identity again before writing.
"""
from pathlib import Path
import os,shutil,datetime,argparse,hashlib,json,runpy,struct,zlib

def sha(data):return hashlib.sha256(data).digest()

def reconstruct(base, delta, manifest):
    """Reuse unchanged ranges from R49. A -1 offset consumes consecutive delta bytes."""
    if len(base)!=0x750000 or sha(base).hex()!=manifest["base_sha256"]:
        raise ValueError("È richiesta la microSD della R49 originale abbinata alla camera")
    output=bytearray()
    position=0
    for start, count in manifest["blocks"]:
        if type(start) is not int or type(count) is not int or count<=0 or len(output)+count>len(base):
            raise ValueError("Dimensione blocco non valida")
        if start==-1:
            if position+count>len(delta):
                raise ValueError("Aggiornamento incompleto")
            output.extend(delta[position:position+count])
            position+=count
        elif 0<=start and start+count<=len(base):
            output.extend(base[start:start+count])
        else:
            raise ValueError("Intervallo fuori immagine")
    if len(output)!=len(base) or position!=len(delta):
        raise ValueError("Dimensione aggiornamento errata")
    return bytes(output)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sd',required=True)
    parser.add_argument('--backup')
    parser.add_argument('--check',action='store_true',help='Verifica senza scrivere sulla scheda')
    args=parser.parse_args()
    source=Path(__file__).resolve().parent
    sd=Path(args.sd).resolve(strict=True)
    if not sd.is_dir() or sd==source:
        raise ValueError('Indica la SD montata, distinta dalla cartella del pacchetto')
    lib=runpy.run_path(str(source/'sd_support.py'))
    read,write,path=lib['read'],lib['write'],lib['path']
    if (sd==Path(sd.anchor) and os.name!='nt') or sd in source.parents or source in sd.parents:
        raise ValueError('Estrai il pacchetto sul computer e seleziona la microSD della QC5')
    if any(f.name.lower().startswith('system.bin') for f in sd.iterdir()):
        raise ValueError('La scheda contiene un avvio di fabbrica. Verifica la scheda.')
    if read(sd,'Q73ARM.BIN',8)!=bytes(8):
        raise ValueError('Operazione pendente. Nessun aggiornamento preparato.')
    listing=json.loads(read(source,'PACCHETTO.json'))
    files={}
    for name in ['qc5-installer/manifest.json','qc5-installer/recordings.delta','qc5-installer/Q73BOOT.IMG']:
        row=listing['files'][name]
        data=read(source,name,row['bytes'])
        if sha(data).hex()!=row['sha256']:raise ValueError('Pacchetto danneggiato: '+name)
        files[name]=data
    manifest=json.loads(files['qc5-installer/manifest.json'])
    base_image=read(sd,'QC5UPD.BIN',0x750200)
    payload=reconstruct(base_image[512:],files['qc5-installer/recordings.delta'],manifest)
    loader=files['qc5-installer/Q73BOOT.IMG']
    if len(payload)!=0x750000 or sha(payload).hex()!=manifest['target_sha256']:
        raise ValueError('Immagine firmware non abbinata al pacchetto')
    if sha(loader).hex()!=manifest['files']['Q73BOOT.IMG']['sha256']:
        raise ValueError('Caricatore non abbinato al pacchetto')
    relative=args.backup or read(sd,'qc5-current-unit.txt').decode().strip()
    unit,snapshot,back,old_manifest,old_loader=lib['unit_pair'](sd,relative)
    if read(sd,'QC5FULL.BIN',len(back))!=back:
        raise ValueError('Copia di ripristino diversa dal backup selezionato')
    if read(sd,'Q73BOOT.IMG',len(loader))[:64]!=loader[:64]:
        raise ValueError('Caricatore della scheda incompatibile')
    # The existing native boot policy must accept the new loader
    # without changing ENV. Original backups retain their original loader.
    if loader[:64]!=old_loader[:64] or len(loader)!=len(old_loader):
        raise ValueError('Il nuovo caricatore richiede una diversa configurazione di avvio')
    header=bytearray(back[:512]);header[:8]=b'QC5U73\0\0'
    struct.pack_into('<I',header,28,2)
    header[192:224]=sha(payload);header[224:256]=back[192:224]
    header[480:512]=sha(header[:480]);forward=bytes(header)+payload
    journal=bytearray(512);journal[:8]=b'QT4LOG\r\n';struct.pack_into('<I',journal,8,1)
    journal[32:64]=sha(payload);struct.pack_into('<I',journal,508,zlib.crc32(journal[:508]))
    if payload[0x4b0000:0x4b8000]!=b'\xff'*0x8000:
        raise ValueError('Area riservata non valida')
    controls={'Q73BOOT.IMG':loader,'QC5UPD.BIN':forward,'Q73LOG.BIN':journal}
    previous={k:read(sd,k,len(v)) for k,v in controls.items()}
    # Qualify the exact R49 update and unit binding used for this release.
    old=previous['QC5UPD.BIN']
    if (old!=base_image or sha(previous['Q73BOOT.IMG']).hex()!='6e8db3984697c6d33c6986dad970e3c8105187c71452c2fd281016c05b25669d'
        or old[:192]!=forward[:192] or old[224:480]!=forward[224:480]
        or sha(old[:480])!=old[480:512] or sha(old[512:])!=old[192:224]
        or old[192:224].hex()!='ac1220920e9a78df523f81a8a9e34deae4b9addc59ac1b221306e7c5be0f4316'):
        raise ValueError('Richiesta la scheda R49 abbinata a questa QC5')
    if (sha(payload).hex()!='68f2202b73df0e1af5897e7d93c3efea6127fc3e2d9c2baa6f40954387dcad15'
        or sha(loader).hex()!='9d607348214af5239a7b292f66282ec2130503d5e611ac77b6a23b70744f6544'):
        raise ValueError('Immagine o caricatore diversi dalla R50 verificata')
    for key in [*controls,'Q73ARM.BIN']:
        if path(sd,key+'.NEW').exists():
            raise ValueError('Controlla i file temporanei prima di proseguire')
    if shutil.disk_usage(sd).free < 32*1024*1024:
        raise ValueError('Servono almeno 32 MiB liberi sulla microSD')
    if args.check:
        print('QC5 R50 verificata. La scheda è rimasta invariata.')
        return
    archive=path(sd,'qc5-backups')/('before-r50-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S-%f'))
    archive.mkdir()
    for key,data in previous.items():
        write(archive,key,data)
    lib['sync']()
    for key,data in controls.items():
        write(sd,key,data)
    lib['sync']()
    if any(read(sd,k)!=v for k,v in controls.items()) or read(sd,'Q73ARM.BIN')!=bytes(8):
        raise ValueError('Rilettura non riuscita. Non avviare la camera.')
    write(sd,'Q73ARM.BIN',b'QC5U73\r\n')
    lib['sync']()
    print('QC5 R50 pronta. Espelli la microSD, inseriscila nella stessa QC5 spenta e accendi senza Reset.')

if __name__=='__main__':
    try:main()
    except (ValueError,OSError,KeyError,TypeError,struct.error) as error:
        raise SystemExit('Aggiornamento non completato. '+str(error))
