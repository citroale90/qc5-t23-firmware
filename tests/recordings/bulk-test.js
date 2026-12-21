async function bulkFixtures(){
 const el=id=>document.getElementById(id);
 el('card-rec').classList.add('open');
 const click=id=>el(id).click(), boxes=()=>[...document.querySelectorAll('.rec-select input')];
 const idle=async test=>{for(let i=0;i<800;i++){if(test())return;await Promise.resolve()}throw Error('state '+recBatch?.phase+' '+rb('detail').textContent)};
 const prepared=()=>idle(()=>recBatch?.phase==='ready');
 const finished=()=>idle(()=>!recBatch);
 const set=async(active)=>{
  const pageSize=active==='sd'?64:32, count=active==='sd'?137:67;
  const make=i=>({name:'QC5'+'-0000000000000001-'+i.toString(16).padStart(16,'0')+'.mkv',size_bytes:4096+i,modified_ms:1720000000000-i});
  let videos=Array.from({length:count},(_,i)=>make(i)),deleted=[],rev=9,issue='',requests=0;
  recRevision=rev;recSource=active;recToken='csrf';
  const cursor=f=>f.modified_ms+'-'+f.name;
  recRequest=(op,b,cb)=>{
   if(op==='status')return cb({ok:true,status:{rev,target:active},token:'csrf'});
   if(op.startsWith('list')){
    let i=op==='list'?0:videos.findIndex(f=>op==='list?before='+cursor(f))+1;
    const files=videos.slice(i,i+pageSize),truncated=i+pageSize<videos.length;
    const d={ok:true,source:active,files,truncated,next:truncated?cursor(files.at(-1)):''};
    if(issue==='partial'&&i){d.next='';d.truncated=true}
    if(issue==='duplicate'&&i)d.files[0]=videos[0];
    if(issue==='part')d.files[0]={...videos[0],name:videos[0].name+'.part'};
    return cb(d);
   }
   check(op==='delete','single operation only');requests++;
   const p=Object.fromEntries(new URLSearchParams(b));
   const i=videos.findIndex(f=>f.name===p.file);
   check(p.source===active&&p.token==='csrf'&&p.rev===String(rev)&&i>=0&&p.bytes===String(videos[i].size_bytes),'exact delete');
   if(issue==='failure'&&requests===2)return cb({ok:false,error:'unavailable'});
   deleted.push(videos.splice(i,1)[0].name);
   if(issue==='stop')click('rb-cancel');
   cb({ok:true,result:'deleted'});
  };
  recLoadList();check(boxes().length===pageSize&&rb('selected').disabled,'page');
  check(el('rec-list').scrollWidth<=el('rec-list').clientWidth+1&&el('rec-bulk').scrollWidth<=el('rec-bulk').clientWidth+1,'width');
  click('rb-visible');check(recPicked.size===pageSize,'loaded not all');click('rb-visible');
  boxes()[1].click();check(rb('visible').indeterminate,'partial');click('rec-older');boxes().at(-1).click();
  check(recPicked.size===2,'append');let wanted=[...recPicked];
  click('rb-selected');await prepared();
  check(rb('items').children.length===2&&document.activeElement===rb('cancel'),'review');
  click('rb-cancel');check(!requests&&recPicked.size===2,'cancel selection');
  click('rb-selected');await prepared();click('rb-confirm');click('rb-confirm');await finished();
  check(requests===2&&String(deleted)===String(wanted),'only selection');
  for(const kind of ['partial','duplicate','part']){
   issue=kind;click('rb-all');await idle(()=>recBatch.phase==='error');
   check(rb('confirm').disabled&&requests===2,kind);click('rb-cancel');
  }
  issue='';click('rb-all');await prepared();check(rb('confirm').textContent.includes('('+(count-2)+')'),'all pages');click('rb-cancel');check(requests===2,'cancel all');
  click('rb-all');await prepared();rev++;click('rb-confirm');await idle(()=>recBatch.phase==='error');check(requests===2,'stale');rev--;click('rb-cancel');
  requests=0;issue='failure';click('rb-all');await prepared();click('rb-confirm');await finished();
  check(requests===2&&videos.length===count-3&&rb('result').textContent.includes('1 '),'partial error');
  issue='stop';click('rb-all');await prepared();click('rb-confirm');await finished();
  check(requests===3&&videos.length===count-4,'stop');
  issue='';click('rb-all');await prepared();
  videos.unshift(make(999));click('rb-confirm');await finished();
  check(videos.length===1&&videos[0].name===make(999).name&&deleted.length===count,'snapshot');
  click('rb-all');await prepared();click('rb-confirm');await finished();
  check(videos.length===0&&el('rec-bulk').hidden&&rb('all').disabled,'empty');
 };
 for(const name of ['smb','ftp','sd'])await set(name);
}
