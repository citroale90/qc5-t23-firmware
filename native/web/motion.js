/* Native controls follow the QC5 status/config contract. */
var motionBusy=false,motionPollBusy=false,motionEnabled=false,motionToken='';
function motionCheckStatus(){
 if(motionBusy||motionPollBusy)return;
 motionPollBusy=true;
 cameraControlRequest('/api/motion/status',null,function(d){
  motionPollBusy=false;
  var label=document.getElementById('motion-status'),button=document.getElementById('motion-btn');
  var m=d.ok&&d.motion;
  motionToken=m&&m.local_only&&!m.custom_schedule&&d.token||'';
  if(!motionToken){
   button.disabled=true;button.removeAttribute('aria-pressed');
   label.textContent=qc5Text(d.result||'Stato del movimento non disponibile');return;
  }
  motionEnabled=!!m.enabled;
  button.textContent=raText("Configura movimento","Configure motion");
  button.setAttribute('aria-pressed',String(motionEnabled));
  button.classList.remove('off');
  button.disabled=false;
  var text=[];
  if(!motionEnabled)text.push('Registrazione su movimento disattivata.');
  else{
   text.push(m.suppressed?'In attesa che la scena torni ferma.':!m.primed?'Rilevamento in avvio…':m.moving?'Movimento rilevato.':'In attesa di movimento.');
   text.push(raText("Sensibilità ","Sensitivity ")+m.sensitivity+" · "+m.post_seconds+raText(" s dopo il movimento"," s after motion"));
  }
  label.textContent=text.map(function(k){return qc5Text(k)}).join(' ');
 });
}
function motionToggle(){recSettings(null,true)}
