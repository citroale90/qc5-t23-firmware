const fs=require('node:fs'),os=require('node:os'),path=require('node:path'),cp=require('node:child_process');
const tmp=fs.mkdtempSync(path.join(os.tmpdir(),'qc5-ui-'));
const chrome=cp.spawn(process.env.CHROME || '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',['--headless=new','--disable-background-networking','--disable-sync','--no-default-browser-check','--no-first-run','--disable-extensions','--user-data-dir='+tmp,'--host-resolver-rules=MAP * ~NOTFOUND','--autoplay-policy=no-user-gesture-required','--mute-audio','--incognito','--remote-debugging-pipe','about:blank'],{stdio:['ignore','ignore','ignore','pipe','pipe']});
const seconds=10;
let sockets=new Set(),closes=0,statuses=[],errors=[],log=[];
let id=0,pending={},buf='',sessionId;
chrome.stdio[4].on('data',d=>{buf+=d.toString();let j;while((j=buf.indexOf('\0'))>=0){const v=JSON.parse(buf.slice(0,j));buf=buf.slice(j+1);if(v.id&&pending[v.id]){pending[v.id](v.result||v.error);delete pending[v.id]}if(v.method==='Network.webSocketCreated'&&v.params.url.endsWith('/media'))sockets.add(v.params.requestId);
if(sockets.has(v.params?.requestId)){if(v.method==='Network.webSocketClosed')closes++;
if(v.method==='Network.webSocketHandshakeResponseReceived')statuses.push(v.params.response.status);
if(v.method==='Network.webSocketFrameError')errors.push(v.params.errorMessage)}
if(v.method==='Runtime.exceptionThrown')console.error(v.params.exceptionDetails.exception?.description?.slice(0,200))}})
function send(method,params={}){return new Promise(ok=>{pending[++id]=ok;chrome.stdio[3].write(JSON.stringify({id,method,params,sessionId})+'\0')})}
const wait=ms=>new Promise(r=>setTimeout(r,ms)),ev=async expression=>(await send("Runtime.evaluate",{expression,returnByValue:true,awaitPromise:true})).result?.value;
let limit=setTimeout(()=>{chrome.kill();process.exit(2)},(seconds+25)*1000);
(async()=>{let {targetId}=await send('Target.createTarget',{url:'about:blank'});sessionId=(await send('Target.attachToTarget',{targetId,flatten:true})).sessionId;
await send('Runtime.enable');await send('Page.enable');await send('Network.enable',{maxTotalBufferSize:1000000,maxResourceBufferSize:65536});await send('Emulation.setDeviceMetricsOverride',{width:390,height:844,deviceScaleFactor:1,mobile:true});
const assert=require('node:assert/strict');
await send('Page.navigate',{url:process.argv[2]});
let result;
for(let i=0;i<60;i++){
 result=await ev("document.body?.textContent?.trim()?.slice(0,100)");
 if(result?.startsWith('PASS-FORM')||result?.startsWith('FAIL-FORM'))break;
 await wait(100);
}
assert.equal(result,'PASS-FORM');
assert.equal(await ev('document.documentElement.lang'),process.argv[3]);
console.log(process.argv[3],result);
await send('Browser.close');clearTimeout(limit);
})().catch(err=>{console.error(err.message);chrome.kill();process.exitCode=2;setTimeout(()=>process.exit(2),500)});
chrome.on('close',()=>{fs.rmSync(tmp,{recursive:true,force:true,maxRetries:5,retryDelay:200});clearTimeout(limit)});
