"""Synthetic FTP receiver, loopback only. No directories on real storage servers."""
import time,threading,socketserver,socket,subprocess,tempfile,hashlib,os,json
from pathlib import Path
assert __debug__
os.umask(0o077)
data={}
class Receiver(socketserver.StreamRequestHandler):
 def send(self,s):self.wfile.write((s+'\r\n').encode())
 def handle(self):
  self.connection.settimeout(8)
  self.send('220 local test')
  dirs=[]
  while True:
   ln=self.rfile.readline(512).decode().strip()
   if not ln:return
   cmd,_,a=ln.partition(' ')
   if cmd=='USER':self.send('331 Password')
   elif cmd=='PASS':self.send('230 OK')
   elif cmd=='TYPE':self.send('200 OK')
   elif cmd=='CWD':
    if a=='missing':self.send('550 Not found');continue
    dirs.append(a);self.send('250 OK')
   elif cmd=='SIZE':self.send('213 '+str(len(data[a])) if a in data else '550 Missing')
   elif cmd in ('EPSV','PASV'):
    if dirs==['pasv'] and cmd=='EPSV':self.send('502 No EPSV');continue
    ps=socket.socket()
    ps.bind(('127.0.0.1',0));ps.listen(1);ps.settimeout(4)
    port=ps.getsockname()[1]
    if cmd=='EPSV':self.send('229 Entering Extended Passive Mode (|||%s|)'%port)
    else:self.send('227 Entering Passive Mode (127,0,0,1,%d,%d)'%divmod(port,256))
   elif cmd in ('MLSD','RETR'):
    if cmd=='RETR':assert dirs==['clips','qc5-qc5_001122334455']
    if dirs==['unsupported']:ps.close();self.send('502 No MLSD');continue
    self.send('150 Data')
    with ps,ps.accept()[0] as ds:
     if cmd=='MLSD':
      names={():['rooms','clips','clips'],('rooms',):['Città & Mare']+['A%02d'%i for i in reversed(range(34))],('clips',):['qc5-qc5_001122334455'],('pasv',):['fallback'],('interrupted',):['partial']}.get(tuple(dirs),[])
      for n in names:ds.sendall(('modify=20261210111223;Type=Dir;perm=el; '+n+'\r\n').encode())
      ds.sendall(b'type=pdir; ..\r\ntype=cdir; .\r\ntype=dir; .hidden\r\ntype=dir; invalid/path\r\ntype=dir; x\xffz\r\ntype=dir;type=file; ambiguous\r\ntype=OS.unix=slink; link\r\n')
      for file,content in data.items():ds.sendall(('type=file;size=%d;modify=20261210111223; %s\r\n'%(len(content),file)).encode())
      ds.sendall(b'type=file;size=10; bad.part\r\n')
     else:ds.sendall(data[a])
    self.send('426 Interrupted' if dirs==['interrupted'] else '226 OK')
   elif cmd=='DELE':
    assert dirs==['clips','qc5-qc5_001122334455'] and a=='QC5-00000000000004d2-0000000000000001.mkv'
    del data[a];self.send('250 OK')
   elif cmd=='STOR':
    assert dirs==['clips','qc5-qc5_001122334455'] and a.endswith('.part')
    self.send('150 Data')
    with ps,ps.accept()[0] as ds:
     ds.settimeout(4);data[a]=ds.makefile('rb').read(500000)
    self.send('226 OK')
   elif cmd=='RNFR':name=a;self.send('350 Ready')
   elif cmd=='RNTO':
    assert a not in data and a.endswith('.mkv')
    data[a]=data.pop(name);self.send('250 OK')
   else: self.send('500 Unexpected')

with tempfile.TemporaryDirectory() as tmp:
 for i,n in [(1,246126),(2,287147)]:data['QC5-00000000000004d2-%016x.mkv'%i]=b'A'*n
 socketserver.TCPServer.allow_reuse_address=True
 with socketserver.TCPServer(('127.0.0.1',21561),Receiver) as srv:
  thr=threading.Thread(target=srv.serve_forever,daemon=True);thr.start()
  try:
   subprocess.run([Path.cwd()/'test-record','ftp'],cwd=tmp,check=True,timeout=40)
   assert list(data)==['QC5-00000000000004d2-0000000000000002.mkv']
  finally:srv.shutdown()
