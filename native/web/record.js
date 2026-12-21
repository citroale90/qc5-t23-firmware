/* Same-origin camera recordings. SMB credentials stay on the camera. */
var recActive=false,recEnabled=false,recToken='',recPollBusy=false,playbackId=0,playbackRequest=null,playbackUrl=null,playbackAudio=null;
function recReleaseDownload(){if(playbackAudio){playbackAudio.close();playbackAudio=null;}if(playbackRequest){playbackRequest.abort();playbackRequest=null}if(playbackUrl){URL.revokeObjectURL(playbackUrl);playbackUrl=null}}
function cameraControlRequest(path,form,cb,timeout){
 var xhr=new XMLHttpRequest();xhr.open(form?'POST':'GET',path,true);xhr.timeout=timeout||15000;
 if(form)xhr.setRequestHeader('Content-Type','application/x-www-form-urlencoded');
 xhr.onload=function(){
  var data;try{data=JSON.parse(xhr.responseText)}catch(e){data=null}
  cb(data&&typeof data.ok==='boolean'?data:{ok:false,result:qc5Text(xhr.status===404?'Comando non disponibile su questa versione.':'Stato non disponibile')});
 };
 xhr.onerror=xhr.ontimeout=function(){cb({ok:false,result:qc5Text("Camera non raggiungibile")})};xhr.send(form||null);
}
function recRequest(path,form,cb){cameraControlRequest('/api/rec/'+path,form,cb)}
var recRevision=null,recSource='',recListing=false,recNext='',recDeferred=false,recOlderShown=false;
var recLastClips=null,recLastPhase=0,recListSerial=0,recEmpty=false;
function recEmptyText(){
 if(!recEmpty)return;
 document.getElementById('rec-message').textContent=qc5Text(recLocalActive?'Il video apparirà quando il file sarà chiuso.':(recSource==='smb'||recSource==='ftp')?'Nessun video salvato sul NAS.':recSD?'Nessun video salvato sulla microSD.':'microSD non disponibile.');
}
var recLocalActive=false,recSD=true;
function recCheckStatus(){
 if(recPollBusy||recBusy)return;recPollBusy=true;
 recRequest('status',null,function(d){
  recPollBusy=false;if(recBatch)return;
  var stat=document.getElementById('record-status'),button=document.getElementById('rec-btn');
  var s=d.ok&&d.status;
  recToken=s&&d.token||'';
  if(!s){
   button.disabled=true;stat.textContent=qc5Text(d.result||'Stato non disponibile');
   document.getElementById('rec-dot').classList.remove('active');document.getElementById('rec-time').textContent='';return;
  }
  recActive=!!s.recording;recEnabled=!!s.enabled;recLocalActive=!!s.phase;if(recRevision!==null&&(s.rev!==recRevision||s.target!==recSource)){
   recListSerial++;recListing=false;recDeferred=true;recOlderShown=false;recNext='';
   recLoaded.clear();recPicked.clear();rb('result').hidden=true;
   document.getElementById('rec-list').replaceChildren();document.getElementById('rec-older').hidden=true;
  }
  recRevision=s.rev;recSource=s.target;recBulkUpdate();
  document.getElementById('rec-source').textContent=qc5Text((s.target==='smb'||s.target==='ftp')?'File sul NAS':s.target==='sd'?'File sulla microSD':'File registrati');
  recSD=!!s.sd_ready;document.getElementById('rec-dot').classList.toggle('active',recActive);
  button.textContent=raText('Registrazioni','Recordings');
  button.disabled=recBusy||!recToken;
  ra('open').textContent=raText('Impostazioni registrazione','Recording settings');
  var saving=s.phase===3;
  document.getElementById('rec-time').textContent=qc5Text(saving?'Salvataggio in corso…':recActive?'In registrazione':recEnabled||s.phase===1?'In attesa del registratore':'');
  var a=[qc5Text(saving?'Salvataggio in corso…':recEnabled?'Registrazione continua attiva.':s.policy==='motion'?raText('Registrazione su movimento attiva.','Motion recording enabled.'):raText('Registrazione disattivata.','Recording disabled.'))];
  if(s.target==='sd')a.push(!s.sd_ready?qc5Text('microSD non disponibile.'):s.free_mb==null?qc5Text('Spazio libero sulla microSD non disponibile.'):qc5Text('Sulla microSD restano circa {free} MB su {total} MB.',{free:s.free_mb,total:s.total_mb}));
  else if(s.target==='smb'||s.target==='ftp')a.push(raText('Copia dalla microSD al server tramite ','Copy from microSD to server over ')+s.target.toUpperCase()+'.');
  else a.push(raText('Verifica la destinazione.','Check destination.'));
  if(s.ready)a.push(raText('Durata segmento ','Segment length ')+s.segment_seconds+' s.');
  if(s.failed)a.unshift(qc5Text('Impossibile salvare il video. Controlla la destinazione.'));
  stat.textContent=a.join(' ');
  var reload=recLastClips!==null&&(recLastClips!==s.clips||(recLastPhase&&!s.phase));
  recLastClips=s.clips;recLastPhase=s.phase;
  recEmptyText();
  if(reload)recDeferred=true;
  if(recDeferred&&!recPicked.size&&!recOlderShown&&!recListing&&!recordPlaybackActive&&document.getElementById('card-rec').classList.contains('open'))recLoadList();
 });
}
function recToggle(){
 var panel=document.getElementById('card-rec');if(!panel.classList.contains('open'))toggle('card-rec');
 panel.scrollIntoView({block:'start'});recSettings();
}
function recLoadList(before){
 if(recListing||recBatch)return;
 if(!Number.isInteger(recRevision)||!recToken){recDeferred=true;recCheckStatus();return}
 const revision=recRevision,source=recSource;
 recListing=true;recEmpty=false;recDeferred=false;recBulkUpdate();
 var el=document.getElementById('rec-list'),message=document.getElementById('rec-message'),more=document.getElementById('rec-older');
 more.disabled=true;message.textContent=qc5Text('Lettura dei filmati…');
 var serial=++recListSerial;
 function load(attempt){
 recRequest('list'+(before?'?before='+encodeURIComponent(before):''),null,function(d){
  if(serial!==recListSerial)return;
  if(d.error==='busy'&&attempt<4){setTimeout(function(){load(attempt+1)},500);return;}
  recListing=false;more.disabled=false;recBulkUpdate();
  if(!d.ok||!Array.isArray(d.files)){
   message.textContent=qc5Text(d.source==='ftp'?'Elenco FTP non disponibile.':d.error==='busy'?'Lettore occupato. Riprova tra poco.':d.source==='smb'?'NAS non disponibile. Riprova con Aggiorna lista.':d.result||'Elenco non disponibile');return;
  }
  if(revision!==recRevision||source!==recSource||!recPage(d,source)||(before&&d.files.some(f=>recLoaded.has(f.name)))){
   message.textContent=raText('Elenco cambiato. Aggiorna la lista.','List changed. Please refresh.');return;
  }
  var nas=source==='smb'||source==='ftp';
  document.getElementById('rec-source').textContent=qc5Text(nas?'File sul NAS':'File sulla microSD');
  message.textContent='';
  if(!before){recLoaded.clear();recPicked.clear();recBulkUpdate();el.replaceChildren();el.scrollTop=0;recOlderShown=false;}else recOlderShown=true;
  recNext=d.next;more.hidden=!recNext;more.onclick=function(){if(recNext)recLoadList(recNext)};
  if(!d.files.length&&!before){recEmpty=true;recEmptyText();return;}
  d.files.forEach(function(file){
   var row=document.createElement('div');row.className='rec-item';
   var text=document.createElement('span');text.className='rec-info';text.title=file.name;
   if(nas&&file.modified_ms){
    var t=document.createElement('time'),date=new Date(file.modified_ms);
    t.dateTime=date.toISOString();t.textContent=date.toLocaleString(document.documentElement.lang||'it-IT',{year:'numeric',month:'2-digit',day:'2-digit',hour:'2-digit',minute:'2-digit',second:'2-digit'});text.appendChild(t);
   }else text.textContent=file.name;
   row.appendChild(text);
   var size=document.createElement('span');size.className='rec-size';size.textContent=(file.size_bytes/1048576).toFixed(1)+' MiB';row.appendChild(size);
   var play=document.createElement('button');play.className='btn';play.textContent='▶';play.title=qc5Text("Riproduci");play.setAttribute('aria-label',play.title+' '+text.textContent);play.onclick=function(){recPlay(file.name,file.size_bytes)};row.appendChild(play);
   var link=document.createElement('a');link.className='btn';link.textContent=qc5Text("Scarica");link.href='/api/rec/download?file='+encodeURIComponent(file.name);link.download=file.name.replace('/','_');row.appendChild(link);

   recAddChoice(row,{file:file.name,bytes:file.size_bytes,label:text.textContent,source:source,rev:revision});
   var del=document.createElement('button');del.className='btn off';del.textContent=qc5Text("Elimina");del.onclick=function(){recSettings({file:file.name,bytes:file.size_bytes,label:text.textContent,source:source,rev:revision})};row.appendChild(del);el.appendChild(row);
  });
  recBulkUpdate();
 });
 }
 load(0);
}
function recPlay(name,size){
 var id=++playbackId,v=document.getElementById('rec-video'),label=document.getElementById('rec-player-status');v.onerror=null;v.pause();recReleaseDownload();
 videoPauseForRecording();v.removeAttribute('src');v.load();document.getElementById('rec-player').style.display='block';v.scrollIntoView({block:'nearest'});
 label.textContent=qc5Text("Preparazione del lettore…");
 if(size>QC5RecordedMedia.maxBytes){label.textContent=qc5Text("Filmato oltre 64 MiB: usa Scarica per aprirlo nel tuo lettore.");return;}
 playbackAudio=QC5RecordedMedia.audioPlayer(v);
 v.onerror=function(){if(id===playbackId)label.textContent=qc5Text("Il browser non legge questo formato: usa Scarica e aprilo in VLC.")};
 var attempts=0;
 function startWhenReady(){
  if(id!==playbackId)return;
  recRequest('ready',null,function(d){
   if(id!==playbackId)return;
   if(!d.ok){label.textContent=qc5Text(d.result)||qc5Text("Lettore non disponibile");return;}
   if(!d.ready){if(++attempts<12)setTimeout(startWhenReady,500);else label.textContent=qc5Text("Camera occupata: chiudi il filmato e riprova.");return;}
   /* Buffer only in the browser. One bounded HTTP transfer avoids competing
    * metadata/seek requests to the camera's single download slot. */
   var xhr=new XMLHttpRequest();playbackRequest=xhr;xhr.open('GET','/api/rec/download?file='+encodeURIComponent(name),true);xhr.responseType='blob';xhr.timeout=120000;
   xhr.onprogress=function(e){if(id!==playbackId)return;if(e.loaded>QC5RecordedMedia.maxBytes||(e.lengthComputable&&e.total>QC5RecordedMedia.maxBytes)){xhr.abort();playbackRequest=null;label.textContent=qc5Text("Filmato troppo grande: usa Scarica.");return;}label.textContent=qc5Text("Caricamento del filmato: ")+(e.loaded/1048576).toFixed(1)+' MB';};
   xhr.onload=function(){
    if(id!==playbackId)return;playbackRequest=null;
    if(xhr.status===503&&++attempts<6){setTimeout(startWhenReady,650);return;}
    if(xhr.status!==200||!xhr.response||!xhr.response.size||xhr.response.size>QC5RecordedMedia.maxBytes){label.textContent=qc5Text("Filmato non disponibile: chiudi il lettore e riprova.");return;}
    xhr.response.arrayBuffer().then(function(bytes){
     if(id!==playbackId)return;try{
      var movie=QC5RecordedMedia.parse(bytes);if(playbackAudio)playbackAudio.load(movie);
      playbackUrl=URL.createObjectURL(new Blob(QC5RecordedMedia.mp4Parts(movie),{type:'video/mp4'}));v.src=playbackUrl;v.load();
      label.textContent=qc5Text("Filmato caricato. Premi Play per riprodurlo.");var p=v.play();if(p&&p.catch)p.catch(function(){});
     }catch(error){if(playbackAudio){playbackAudio.close();playbackAudio=null;}label.textContent=qc5Text("Il browser non legge questo formato: usa Scarica e aprilo in VLC.");}
    }).catch(function(){if(id===playbackId)label.textContent=qc5Text("Filmato non disponibile: chiudi il lettore e riprova.");});
   };
   xhr.onerror=xhr.ontimeout=function(){if(id===playbackId){playbackRequest=null;label.textContent=qc5Text("Caricamento interrotto: chiudi il lettore e riprova.");}};
   xhr.send();
  });
 }
 startWhenReady();
}
function recPlayerClose(){var v=document.getElementById('rec-video');playbackId++;recReleaseDownload();v.onerror=null;v.pause();v.removeAttribute('src');v.load();document.getElementById('rec-player').style.display='none';videoResumeAfterRecording()}
/* No credential in URLs, playback requests, preferences or browser storage. */
function ra(id){return document.getElementById('ra-'+id)}
function raText(it,en){return document.documentElement.lang==='en'?en:it}
function recSettings(clip,moveOnly){
 const dialog=document.getElementById('rec-dialog'),form=ra('form'),submit=ra('save');
 if(dialog.open||recBusy)return;
 if(!recToken){recCheckStatus();toast(raText('Attendi la risposta della camera.','Waiting for the camera.'),'err');return}
 if(clip&&(!Number.isInteger(clip.rev)||clip.rev!==recRevision||clip.source!==recSource)){recLoadList();return}
 const endpoint=['host','port','user','share','domain','path'],prefs=['mode','target','post','sensitivity','seconds'];
 let profile=null,busy=false,closed=false;
 form.reset();
 form.querySelectorAll('[data-ra]').forEach(function(n){if(!n.dataset.it)n.dataset.it=n.textContent;n.textContent=raText(n.dataset.it,n.dataset.ra)});
 ra('title').textContent=clip?raText('Eliminare il filmato?','Delete recording?'):raText('Impostazioni registrazione','Recording settings');
 ra('detail').textContent=clip?[clip.source==='sd'?'microSD':'NAS · '+clip.source.toUpperCase(),clip.label,clip.label===clip.file?'':clip.file,raText('Il file sarà eliminato definitivamente.','The file will be permanently deleted.')].filter(Boolean).join('\n'):raText('Caricamento…','Loading…');
 ra('fields').hidden=true;ra('fields').querySelectorAll('input,select').forEach(n=>n.disabled=true);
 ra('error').textContent='';submit.disabled=ra('cancel').disabled=false;
 submit.classList.toggle('off',!!clip);submit.textContent=clip?raText('Elimina','Delete'):raText('Salva','Save');
 function switchMode(){ra('move').hidden=ra('mode').value!=='1'}
 let ticket=0,opened='',after='';
 const picker=ra('picker'),list=ra('dirs'),crumbs=ra('crumbs'),title=ra('title').textContent;
 const isFTP=()=>ra('target').value==='ftp';
 const archive=path=>raText('I video andranno in ','Videos will go to ')+[isFTP()?'':ra('share').value,path,profile.camera].filter(Boolean).join('/');
 const parentOfCamera=path=>{
  const parts=path.split('/'),last=parts[parts.length-1];
  if(profile.camera&&(isFTP()?last:last.toLowerCase())===profile.camera)parts.pop();
  return parts.join('/');
 };
 function preview(){
  const target=ra('target').value;if(target==='sd')return;
  const saved=profile[target],same=saved.hasPassword&&['host','port','user','share','domain'].every(k=>String(saved[k])===ra(k).value);
  ra('pass').required=!same;
  ra('hint').textContent=same?raText('Lascia la password vuota per mantenere quella salvata.','Leave blank to keep the stored password.'):raText('Inserisci la password per questa destinazione.','Enter a password for this destination.');
  const host=ra('host').value,port=ra('port').value;
  ra('server').textContent=host?[host+(port&&port!==(target==='ftp'?'21':'445')?':'+port:''),ra('share').value].filter(Boolean).join(' / '):raText('Collega il server','Connect to server');
  ra('folder').textContent=archive(ra('path').value);
 }
 function endBrowse(choose){
  ++ticket;
  if(choose){ra('path').value=parentOfCamera(opened);preview()}
  picker.hidden=true;ra('fields').hidden=ra('actions').hidden=false;
  ra('title').textContent=title;list.replaceChildren();crumbs.replaceChildren();
  ra('destination').textContent=ra('feedback').textContent='';
  ra('browse').focus();
 }
 function folderButton(text,path){
  const btn=document.createElement('button');btn.type='button';btn.className='btn';
  btn.textContent=text;btn.onclick=()=>loadFolder(path,'');return btn;
 }
 function loadFolder(path,cursor){
  const id=++ticket,ftp=isFTP();
  opened=path;after=cursor;
  ra('choose').disabled=true;ra('more').hidden=true;
  const feedback=ra('feedback');
  feedback.textContent=raText('Lettura cartelle…','Loading folders…');
  ra('destination').textContent=archive(parentOfCamera(path));
  if(!cursor){
   list.replaceChildren();list.scrollTop=0;crumbs.replaceChildren(folderButton(ftp?raText('Cartella iniziale','Home folder'):ra('share').value,''));
   let prefix='';
   for(const name of path.split('/').filter(Boolean)){
    prefix=prefix?prefix+'/'+name:name;crumbs.append('›',folderButton(name,prefix));
   }
   crumbs.scrollTop=crumbs.scrollHeight;
  }
  const params=new URLSearchParams({token:recToken,rev:profile.rev,target:ra('target').value,path,after:cursor});
  for(const k of ['host','port','user','share','domain','pass'])if(!ra(k).disabled)params.set(k,ra(k).value);
  recRequest('folders',params.toString(),d=>{
   if(closed||ticket!==id||picker.hidden)return;
   if(!d.ok||!Array.isArray(d.folders)){
    const msg={
     busy:raText('Server occupato. Riprova tra poco.','Server busy. Try again shortly.'),
     listing:raText('Impossibile leggere le cartelle. Verifica che il server supporti FTP passivo e MLSD.','Cannot list folders. Check that the server supports passive FTP and MLSD.'),
     connect:ftp?raText('Verifica indirizzo, porta e dati di accesso FTP.','Check the FTP address, port and login.'):raText('Verifica il server, la cartella condivisa e i dati di accesso.','Check the server, shared folder and login.'),
     folder:raText('Cartella non accessibile. Scegli un livello precedente.','Cannot open folder. Choose a parent folder.'),
     fields:raText('Verifica i dati di accesso e il nome della cartella.','Check login and folder name.'),
     stale:raText('Le impostazioni sono cambiate. Riaprile.','Settings changed. Reopen them.'),
     denied:raText('Ricarica la pagina.','Reload the page.')
    };
    feedback.textContent=msg[d.error||d.result]||raText('Server non raggiungibile.','Server unreachable.');
    ra('more').textContent=raText('Riprova','Retry');ra('more').hidden=false;return;
   }
   const first=list.childElementCount;
   for(const name of d.folders)list.append(folderButton(name,path?path+'/'+name:name));
   feedback.textContent=list.childElementCount?raText('Apri una sottocartella o scegli quella attuale.','Open a subfolder or use the current folder.'):raText('Nessuna sottocartella visibile.','No visible subfolders.');
   if(cursor&&list.children[first])list.children[first].scrollIntoView({block:'nearest'});
   after=d.folders[d.folders.length-1]||'';
   ra('more').hidden=!(d.more&&after);ra('more').textContent=raText('Altre cartelle','More folders');
   ra('choose').disabled=false;
  });
 }
 ra('browse').onclick=()=>{
  if(!profile||busy||!['smb','ftp'].includes(ra('target').value))return;
  preview();
  for(const k of ['host','share','user','pass','port']){
   if(!ra(k).disabled&&!ra(k).validity.valid){ra(k==='port'?'advanced':'account').open=true;ra(k).reportValidity();return}
  }
  ra('error').textContent='';ra('title').textContent=raText('Scegli una cartella','Choose a folder');
  ra('actions').hidden=ra('fields').hidden=true;picker.hidden=false;
  ra('back').focus();dialog.scrollTop=0;loadFolder(ra('path').value,'');
 };
 ra('more').onclick=()=>loadFolder(opened,after);
 ra('back').onclick=()=>endBrowse(false);ra('choose').onclick=()=>endBrowse(true);
 function switchTarget(){
  const target=ra('target').value,sd=target==='sd';
  ra('net').hidden=ra('protocol').hidden=sd;
  ra('domain-wrap').hidden=ra('samba').hidden=target!=='smb';ra('browse').hidden=sd;
  ra('require').hidden=ra('ftp').hidden=target!=='ftp';
  ra('account').open=!sd&&!profile[target].host;ra('advanced').open=false;
  ra('path').placeholder=isFTP()?raText('Cartella iniziale','Home folder'):raText('Cartella principale','Main folder');
  ra('pass').value='';
  endpoint.concat('pass').forEach(function(k){
   const el=ra(k);el.disabled=sd||(target==='ftp'&&(k==='share'||k==='domain'));
   if(k!=='pass')el.value=sd?'':profile[target][k];
   el.required=!el.disabled&&['host','port','user','share'].includes(k);
  });
  preview();
 }
 function clear(){
  closed=true;++ticket;form.reset();form.querySelectorAll('input').forEach(el=>el.value='');profile=null;
  ra('detail').textContent=ra('folder').textContent='';form.onsubmit=null;
  for(const k of ['server','hint'])ra(k).textContent='';
  for(const k of ['back','more','browse','choose'])ra(k).onclick=null;
  endpoint.forEach(k=>ra(k).oninput=null);ra('target').onchange=null;
 }
 function close(){if(!busy){clear();dialog.close()}}
 dialog.oncancel=function(e){e.preventDefault();if(!picker.hidden)endBrowse(false);else close()};ra('cancel').onclick=close;
 function send(operation){
  if(closed||busy)return;
  const data=new URLSearchParams({token:recToken});
  if(clip){['source','bytes','rev','file'].forEach(k=>data.set(k,clip[k]))}
  else if(profile){
   data.set('rev',profile.rev);
   prefs.concat(endpoint,'pass').forEach(k=>{if(!ra(k).disabled)data.set(k,ra(k).value)});
  }
  busy=recBusy=operation!=='settings';ra('error').textContent='';submit.disabled=true;ra('cancel').disabled=busy;
  recRequest(operation,data.toString(),function(d){
   if(closed)return;
   if(operation!=='settings')recBusy=false;
   busy=false;ra('cancel').disabled=false;
   if(operation==='settings')ra('detail').textContent='';
   submit.disabled=operation==='settings'&&!d.ok;
   if(!d.ok){
    const messages={
     denied:raText('Sessione scaduta. Ricarica la pagina.','Session expired. Reload the page.'),
     stale:raText('Impostazioni cambiate. Chiudi e riapri la finestra.','Settings changed. Close and reopen this window.'),
     card:raText('microSD non disponibile. Verifica che sia inserita e scrivibile.','Check that a writable microSD is inserted.'),
     fields:raText('Verifica indirizzo, credenziali e percorso relativo.','Check address, credentials and relative path.'),
     reload:raText('Salvataggio non confermato. Riapri le impostazioni.','Save not confirmed. Reopen settings.'),
     busy:raText('Registratore occupato. Riprova tra poco.','Recorder busy. Try again shortly.')
    };
    ra('error').textContent=messages[d.result||d.error]||raText('Operazione non riuscita. Controlla la destinazione e i permessi.','Operation failed. Check destination and permissions.');
    ra('error').scrollIntoView({block:'nearest'});return;
   }
   if(operation==='settings'){
    profile=d;ra('fields').hidden=false;ra('detail').textContent='';
    prefs.forEach(k=>{ra(k).disabled=false;ra(k).value=d[k]});
    if(moveOnly)ra('mode').value='1';
    ra('target').onchange=switchTarget;ra('mode').onchange=switchMode;endpoint.forEach(k=>ra(k).oninput=preview);
    switchMode();switchTarget();submit.textContent=raText('Salva','Save');ra('mode').focus();dialog.scrollTop=0;return;
   }
   close();toast(clip?raText('Filmato eliminato','Recording deleted'):raText('Impostazioni salvate','Settings saved'),'ok');
   recPickLoaded(false);recOlderShown=false;recDeferred=true;recCheckStatus();motionCheckStatus();
  });
 };
 form.onsubmit=function(event){
  event.preventDefault();
  if(clip){
   if(event.submitter===submit)send('delete');
  }else if(profile&&picker.hidden)send('save');
 };
 dialog.showModal();
 ra('cancel').focus();
 if(!clip)send('settings');
}

/* A multi-delete is a fixed list of published files. The server still checks
 * one exact basename, destination, revision, size and session token per POST. */
var recLoaded=new Map(),recPicked=new Set(),recBatch=null;
function rb(id){return document.getElementById('rb-'+id)}
function recPickLoaded(checked){
 if(recListing||recBatch)return;
 recPicked.clear();
 for(const [name,item] of recLoaded){
  if(checked)recPicked.add(name);
  item.box.checked=checked;item.row.classList.toggle('rec-picked',checked);
 }
 recBulkUpdate();
}
function recBulkUpdate(){
 const n=recPicked.size,total=recLoaded.size;
 document.getElementById('rec-bulk').hidden=!total;
 rb('visible').checked=total>0&&n===total;
 rb('visible').indeterminate=n>0&&n<total;
 rb('visible').disabled=recListing||!total;
 rb('label').textContent=raText('Seleziona in elenco','Select listed');
 rb('count').textContent=raText(n+' di '+total+' selezionati',n+' of '+total+' selected');
 rb('selected').textContent=raText('Elimina selezione','Delete selected');
 rb('all').textContent=raText('Elimina tutto','Delete all');
 rb('selected').disabled=!n||recListing||!recToken;
 rb('all').disabled=!total||recListing||!recToken;
}
function recAddChoice(row,clip){
 const label=document.createElement('label'),box=document.createElement('input');
 label.className='rec-select';box.type='checkbox';box.className='rec-check';
 box.setAttribute('aria-label',raText('Seleziona ','Select ')+clip.label+' · '+clip.file);
 label.appendChild(box);row.prepend(label);
 recLoaded.set(clip.file,{clip:clip,box:box,row:row});
 box.onchange=function(){
  if(box.checked)recPicked.add(clip.file);else recPicked.delete(clip.file);
  row.classList.toggle('rec-picked',box.checked);recBulkUpdate();
 };
}
function recPage(d,source){
 if(!d||!d.ok||d.source!==source||!Array.isArray(d.files)||typeof d.truncated!=='boolean'||typeof d.next!=='string')return false;
 const prefix='QC5-';
 const names=new Set();
 for(const file of d.files){
  if(!file||typeof file.name!=='string'||file.name.length!==41||!file.name.startsWith(prefix)||
     !/^QC5-[0-9a-f]{16}-[0-9a-f]{16}\.mkv$/.test(file.name)||names.has(file.name)||
     !Number.isSafeInteger(file.size_bytes)||file.size_bytes<1||file.size_bytes>(source==='sd'?64:128)*1048576||
     !Number.isSafeInteger(file.modified_ms)||file.modified_ms<0||file.modified_ms>=1e14)return false;
  names.add(file.name);
 }
 const last=d.files[d.files.length-1];
 return d.truncated?!!last&&d.next===last.modified_ms+'-'+last.name:d.next==='';
}
function recBulk(all){
 if(recBatch||recBusy||recListing||!recLoaded.size||(!all&&!recPicked.size)||!recToken||
    !Number.isInteger(recRevision)||document.getElementById('rec-dialog').open)return;
 const token=recToken,source=recSource,rev=recRevision;
 const dest=source==='sd'?'microSD':'NAS · '+source.toUpperCase();
 const tr=raText,dlg=rb('dialog'),title=rb('title'),detail=rb('detail'),cancel=rb('cancel'),confirm=rb('confirm');
 const progress=rb('progress'),items=rb('items'),result=rb('result');
 const files=new Map(),job={phase:'scan',stop:false};
 let done=0;
 recBatch=job;recBusy=true;
 function valid(){return recBatch===job&&token===recToken&&source===recSource&&rev===recRevision}
 function close(message,refresh){
  if(recBatch!==job)return;
  recBatch=null;recBusy=false;confirm.onclick=cancel.onclick=dlg.oncancel=null;
  items.replaceChildren();dlg.close();
  if(message){result.textContent=message;result.hidden=false}
  if(refresh){recPickLoaded(false);recOlderShown=false;recDeferred=false;recLoadList();recCheckStatus()}
 }
 function stop(){
  if(job.phase==='deleting'){
   job.stop=true;cancel.disabled=true;cancel.textContent=tr('Arresto…','Stopping…');
  }else close('',false);
 }
 function error(text){
  if(recBatch!==job)return;
  job.phase='error';title.textContent=tr('Eliminazione non avviata','Deletion not started');
  detail.textContent=text;confirm.hidden=confirm.disabled=true;items.hidden=true;
  cancel.textContent=tr('Chiudi','Close');cancel.focus();
 }
 function request(path,data){
  return new Promise(resolve=>recRequest(path,data,resolve));
 }
 async function call(path,data){
  for(let tries=0;;tries++){
   if(!valid()||job.stop)return null;
   const reply=await request(path,data);
   if(!reply||reply.error!=='busy'||tries>=5)return reply;
   // Only retry a request explicitly refused before the NAS worker started.
   await new Promise(resolve=>setTimeout(resolve,300+tries*150));
  }
 }
 async function sameArchive(){
  const d=await call('status',null);
  return valid()&&d&&d.ok&&d.token===token&&d.status&&d.status.rev===rev&&d.status.target===source;
 }
 function count(){return tr('Eliminati '+done+' di '+files.size,'Deleted '+done+' of '+files.size)+' · '+dest}
 const stale=tr('La destinazione o la sessione è cambiata. Aggiorna la lista.','Storage or session changed. Refresh the list.');
 const incomplete=tr('Elenco incompleto. Aggiorna la lista e riprova.','Incomplete list. Refresh and retry.');
 async function execute(){
  if(job.phase!=='ready'||recBatch!==job)return;
  job.phase='check';confirm.disabled=true;confirm.hidden=true;items.hidden=true;
  detail.textContent=tr('Verifica destinazione…','Checking storage…');
  if(!await sameArchive()){error(stale);return}
  job.phase='deleting';cancel.textContent=tr('Interrompi','Stop');cancel.focus();
  title.textContent=tr('Eliminazione in corso','Deleting recordings');
  progress.max=files.size;progress.value=0;progress.hidden=false;
  detail.textContent=count()+tr('\nTieni aperta questa pagina.','\nKeep this page open.');
  for(const file of files.values()){
   if(job.stop)break;
   const body=new URLSearchParams({token,source,rev:String(rev),file:file.file,bytes:String(file.bytes)});
   const d=await call('delete',body.toString());
   if(!d&&job.stop)break;
   if(!d||!d.ok||d.result!=='deleted'){
    const why=d&&(d.result==='stale'||d.result==='denied')?stale:
     tr('Ultima eliminazione non confermata. Controlla la lista prima di riprovare.','Last deletion unconfirmed. Check the list before retrying.');
    close(count()+'. '+why,true);return;
   }
   progress.value=++done;detail.textContent=count()+tr('\nTieni aperta questa pagina.','\nKeep this page open.');
  }
  close((done<files.size?tr('Interrotto. ','Stopped. '):'')+count()+'.',true);
 }
 async function prepare(){
  if(all){
   let before='';
   do{
    const d=await call('list'+(before?'?before='+encodeURIComponent(before):''),null);
    if(!valid()||!recPage(d,source)){error(incomplete);return}
    for(const f of d.files){
     if(files.has(f.name)){error(incomplete);return}
     files.set(f.name,{file:f.name,bytes:f.size_bytes});
    }
    before=d.next;
    detail.textContent=dest+' · '+tr('Filmati trovati','Recordings found')+' '+files.size;
   }while(before);
  }else{
   for(const name of recPicked){
    const row=recLoaded.get(name);
    if(!row||row.clip.rev!==rev||row.clip.source!==source){error(stale);return}
    files.set(name,row.clip);
   }
  }
  if(!files.size){error(tr('Nessun filmato completato.','No completed recordings.'));return}
  if(!await sameArchive()){error(stale);return}
  const n=files.size;
  title.textContent=all?tr('Eliminare tutto?','Delete all recordings?'):tr('Eliminare la selezione?','Delete selected recordings?');
  const scope=all?tr('Tutte le pagine, inclusi i filmati non visualizzati.','All pages, including recordings not displayed.'):tr('Solo i filmati selezionati.','Selected recordings only.');
  detail.textContent=dest+' · '+n+tr(n===1?' filmato':' filmati',n===1?' recording':' recordings')+'\n'+scope+'\n'+tr('L’eliminazione è definitiva.','This cannot be undone.');
  if(!all){
   for(const f of files.values()){
    const li=document.createElement('li');li.textContent=f.label+' · '+(f.bytes/1048576).toFixed(1)+' MiB';li.title=f.file;items.appendChild(li);
   }
   items.hidden=false;
  }
  confirm.textContent=tr('Elimina','Delete')+' ('+n+')';confirm.hidden=confirm.disabled=false;
  job.phase='ready';cancel.focus();
 }
 title.textContent=tr('Controllo dei filmati','Checking recordings');detail.textContent=dest;
 items.replaceChildren();items.hidden=progress.hidden=confirm.hidden=confirm.disabled=true;
 cancel.textContent=tr('Annulla','Cancel');cancel.disabled=false;
 cancel.onclick=stop;dlg.oncancel=e=>{e.preventDefault();stop()};
 confirm.onclick=()=>execute().catch(()=>close(count()+'. '+tr('Errore. Verifica la lista.','Error. Check the list.'),true));
 dlg.showModal();cancel.focus();
 prepare().catch(()=>error(incomplete));
}
