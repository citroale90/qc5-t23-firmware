from pathlib import Path
import tempfile,subprocess
root=Path(__file__).resolve().parents[2]/'native/web'
html=(root/'index.html').read_text()
panel=html[html.index('<div class="card" id="card-rec"'):html.index('<!-- IR / Day-Night -->')].replace('display:none','')
css=html[html.index('<style>'):html.index('</head>')]
test=Path('bulk-test.js').read_text()+r"""
let delayed=null,browseCalls=[],delayNext=false,failNext=false;
let sent=[],saved=[],profile={ok:true,camera:"qc5-qc5_001122334455",rev:0,mode:1,target:'smb',seconds:60,post:10,sensitivity:60,
 smb:{host:'example.test',port:445,user:'camera',share:'cam',domain:'',path:'',hasPassword:true},
 ftp:{host:'',port:21,user:'',share:'',domain:'',path:'',hasPassword:false}};
function recRequest(op,body,cb){
 const p=Object.fromEntries(new URLSearchParams(body));sent.push(op);
 if('code' in p||'new_code' in p||'confirmation' in p||p.token!=='csrf')throw Error('unexpected fields');
 if(op==='settings')return cb(profile);
 if(op==='folders'){
  check(!('mode' in p)&&p.rev==='0','folder fields');
  if(p.target==='smb')check(p.share==='cam','share');
  else check(p.target==='ftp'&&!('share' in p)&&!('domain' in p)&&p.port==='2121','ftp fields');
  browseCalls.push(p);
  if(delayNext){delayNext=false;delayed=cb;return}
  if(failNext){failNext=false;return cb({ok:false,error:'folder'})}
  if(p.path==='')return cb({ok:true,more:!p.after,folders:p.after?['Estate']:['Città & Mare']});
  return cb({ok:true,more:false,folders:p.path==='Città & Mare'?['qc5-qc5_001122334455']:[]});
 }
 saved.push(p);cb({ok:true});
}
function qc5Text(s){return s}function recCheckStatus(){}function motionCheckStatus(){}function toast(){}
var recBusy=false;recToken='csrf';recSource='smb';recRevision=0;
function check(condition,label){if(!condition)throw Error(label)}
const dlg=document.getElementById('rec-dialog');
function press(id){ra(id).click()}
function fill(k,v){const n=ra(k);n.value=v;n.dispatchEvent(new Event('input'));n.dispatchEvent(new Event('change'))}
function settings(){
 press('open');check(!ra('fields').hidden&&dlg.open,'settings');
 check(dlg.scrollWidth<=dlg.clientWidth+1,'overflow');
}
try{
 settings();check(ra('pass').value===''&&!ra('pass').required,'blank');
 check(!ra('advanced').open&&!ra('account').open&&!ra('browse').hidden,'simple view');
 press('browse');check(!ra('picker').hidden&&ra('actions').hidden&&!ra('more').hidden&&ra('dirs').childElementCount===1,'browse');
 check(ra('dirs').firstChild.textContent==='Città & Mare'&&browseCalls[0].pass===''&&browseCalls[0].port==='445','accent');
 press('more');check(ra('more').hidden&&ra('dirs').childElementCount===2&&browseCalls[1].after==='Città & Mare','pagination');
 ra('dirs').firstChild.click();check(ra('crumbs').children.length===2,'child');
 ra('dirs').firstChild.click();check(!ra('choose').disabled&&!ra('dirs').childElementCount&&ra('feedback').textContent.length,'empty');
 check(ra('destination').textContent.endsWith('cam/Città & Mare/qc5-qc5_001122334455')&&!ra('destination').textContent.includes('qc5-qc5_001122334455/qc5-qc5_001122334455'),'no duplicate');
 press('choose');check(ra('picker').hidden&&ra('path').value==='Città & Mare'&&!saved.length,'draft only');
 press('browse');ra('crumbs').firstChild.click();press('back');check(ra('path').value==='Città & Mare','back');
 failNext=true;press('browse');check(!ra('more').hidden&&ra('choose').disabled&&ra('feedback').textContent.length,'error');
 press('more');check(!ra('choose').disabled,'retry');press('back');
 delayNext=true;press('browse');press('back');delayed({ok:true,folders:['Old']});check(!ra('dirs').childElementCount,'late');
 check(!saved.length&&dlg.scrollWidth<=dlg.clientWidth+1,'no writes or overflow');
 ra('account').open=true;fill('host','other.test');check(ra('pass').required,'new server');
 const count=browseCalls.length;press('browse');check(ra('picker').hidden&&browseCalls.length===count,'no password reuse');
 press('save');check(!saved.length,'missing secret');
 fill('target','ftp');check(ra('port').value==='21'&&ra('samba').hidden,'ftp');
 check(!ra('browse').hidden&&!ra('ftp').hidden&&!ra('advanced').open&&ra('domain').disabled,'simple ftp');
 fill('user','test');fill('pass','PW&+=');fill('host','test.example');fill('port','2121');
 press('browse');check(!ra('picker').hidden&&ra('crumbs').firstChild.textContent.length>0&&browseCalls.at(-1).pass==='PW&+=','ftp root');
 press('more');check(ra('dirs').childElementCount===2&&browseCalls.at(-1).after==='Città & Mare','ftp cursor');
 ra('dirs').firstChild.click();ra('dirs').firstChild.click();
 check(!ra('choose').disabled&&!ra('dirs').childElementCount&&ra('destination').textContent.endsWith('Città & Mare/qc5-qc5_001122334455'),'ftp nested empty');
 press('choose');check(ra('path').value==='Città & Mare'&&!saved.length,'ftp pending');
 press('browse');ra('crumbs').firstChild.click();press('back');check(ra('path').value==='Città & Mare','ftp cancel');
 failNext=true;press('browse');check(ra('choose').disabled&&!ra('more').hidden,'ftp unavailable');press('more');press('back');
 press('save');
 check(!dlg.open&&saved[0].pass==='PW&+='&&saved[0].target==='ftp'&&saved[0].path==='Città & Mare'&&saved[0].port==='2121'&&!('share' in saved[0])&&!ra('pass').value,'ftp submit');
 profile.ftp={host:'test.example',user:'test',port:2121,domain:'',share:'',path:'',hasPassword:true};
 settings();fill('target','ftp');press('browse');check(!ra('picker').hidden&&!browseCalls.at(-1).pass,'ftp saved secret');
 press('back');fill('host','new.example');const calls=browseCalls.length;press('browse');check(ra('picker').hidden&&browseCalls.length===calls,'ftp new server');press('cancel');
 settings();fill('target','sd');check(ra('browse').hidden&&ra('net').hidden,'sd local only');fill('mode','2');press('save');
 check(!dlg.open&&saved[1].target==='sd'&&saved[1].mode==='2'&&!('pass' in saved[1]),'sd');
 settings();fill('mode','0');press('save');check(saved[2].mode==='0'&&saved[2].target==='smb','off');
 const clip={source:'smb',rev:0,file:'fake.mkv',label:'sample',bytes:12};
 recSettings(clip);press('cancel');check(saved.length===3,'cancel');
 recSettings(clip);check(document.activeElement===ra('cancel')&&ra('fields').hidden,'safe default');press('save');check(saved[3].file==='fake.mkv'&&sent.at(-1)==='delete','delete');
 check(!ra('change')&&!ra('code')&&!ra('lock'),'old controls');
 recSettings(null,true);check(ra('mode').value==='1'&&!ra('move').hidden,'motion');press('cancel');
 let complete;const previous=recRequest;
 recRequest=(op,b,cb)=>{complete=cb};press('open');check(ra('save').disabled,'waiting');
 press('cancel');recSettings(clip);complete(profile);
 check(ra('fields').hidden&&dlg.open&&ra('detail').textContent.includes('fake.mkv'),'late reply');
 press('cancel');press('open');complete({ok:false,result:'denied'});
 check(ra('save').disabled&&ra('error').textContent.length>0,'failed closed');press('cancel');
 recRequest=previous;settings();press('cancel');check(!dlg.open&&saved.length===4,'no silent saves');
 profile.smb.port=1445;settings();press('browse');ra('dirs').firstChild.click();press('choose');press('save');
 check(saved[4].port==='1445'&&saved[4].path==='Città & Mare'&&saved[4].pass===''&&saved.length===5,'explicit save');
 bulkFixtures().then(()=>{document.body.textContent='PASS-FORM'}).catch(e=>{document.body.textContent='FAIL-FORM '+e.message});
}catch(e){document.body.textContent='FAIL-FORM '+e.message}
"""
with tempfile.TemporaryDirectory() as tmp:
 path=Path(tmp)/'test.html'
 for lang in ['it','en']:
  path.write_text('<!doctype html><html lang="'+lang+'"><head><meta name="viewport" content="width=device-width,initial-scale=1"><meta charset="utf-8">'+css+'</head><body>'+panel+'<script>'+(root/'record.js').read_text()+'</script><script>'+test+'</script></body></html>')
  subprocess.run(['node','ui-fixture.cjs',path.as_uri(),lang],timeout=45,check=True)
