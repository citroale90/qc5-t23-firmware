#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Offline SD preparation/recovery. No network, raw disk or flash access."""
from pathlib import Path,PurePosixPath
import argparse,hashlib,json,os,re,stat,struct,zlib,datetime
CONTROL=['Q73ARM.BIN','Q73LOG.BIN','Q73BOOT.IMG','QC5UPD.BIN','QC5FULL.BIN']
SIZE=0x750200

def sha(b):return hashlib.sha256(b).digest()
def path(sd,relative):
 rel=PurePosixPath(relative)
 if rel.is_absolute() or '..' in rel.parts:raise ValueError('Percorso fuori dalla SD')
 p=sd
 for part in rel.parts:
  p=p/part
  if p.is_symlink():raise ValueError('Collegamento non consentito: '+relative)
 return p
def read(sd,relative,size=None):
 p=path(sd,relative);s=p.stat()
 if not stat.S_ISREG(s.st_mode) or s.st_nlink!=1 or (size is not None and s.st_size!=size):raise ValueError('File non regolare o dimensione errata: '+relative)
 return p.read_bytes()
def write(sd,relative,data):
 p=path(sd,relative);tmp=path(sd,relative+'.NEW')
 if p.exists() and not p.is_file():raise ValueError('Destinazione non regolare')
 if tmp.exists():
  raise ValueError("File temporaneo già presente. Verifica la scheda prima di riprovare.")
 fd=os.open(str(tmp),os.O_WRONLY|os.O_CREAT|os.O_EXCL|getattr(os,'O_NOFOLLOW',0),0o600)
 try:
  at=0
  while at<len(data):
   n=os.write(fd,data[at:])
   if n<=0:raise OSError('Scrittura incompleta')
   at+=n
  os.fsync(fd)
 finally:os.close(fd)
 if tmp.read_bytes()!=data:raise ValueError('Rilettura SD diversa')
 os.replace(str(tmp),str(p))
def sync():getattr(os,'sync',lambda:None)()
def unit_pair(sd,relative):
 rel=PurePosixPath(relative.removeprefix('/mnt/sda0/'))
 if len(rel.parts)!=2 or rel.parts[0]!='qc5-backups' or not re.fullmatch(r'unit-[A-Za-z0-9]{6}',rel.parts[1]):raise ValueError('Cartella del backup non valida')
 u=str(rel);a=read(sd,u+'/original-1.bin',0x800000);b=read(sd,u+'/original-2.bin',0x800000);back=read(sd,u+'/QC5FULL.BIN',SIZE)
 if a!=b:raise ValueError('Le due letture del backup non coincidono')
 if back[:8]!=b'QC5R73\0\0' or struct.unpack_from('<6I',back,8)!=(512,0x750000,0x40000,0x790000,0x8000,1) or back[512:]!=a[0x40000:0x790000] or sha(back[:480])!=back[480:512] or sha(back[512:])!=back[192:224]:raise ValueError('Capsula di recupero non valida')
 for at,n,off in [(0,0x3c000,96),(0x790000,0x30000,128),(0x7c0000,0x40000,160)]:
  if sha(a[at:at+n])!=back[off:off+32]:raise ValueError('Capsula di altra camera')
 # Each backup retains its original loader and manifest across later SD upgrades.
 local=path(sd,u+'/Q73BOOT.IMG').exists()
 kit=u if local else 'qc5-installer'
 m=json.loads(read(sd,kit+'/manifest.json'));loader=read(sd,kit+'/Q73BOOT.IMG')
 if sha(loader).hex()!=m['files']['Q73BOOT.IMG']['sha256'] or not re.fullmatch('[0-9a-f]{64}',m['target_sha256']):raise ValueError('Caricatore o manifesto non valido')
 return u,a,back,m,loader
