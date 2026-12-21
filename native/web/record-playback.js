/* SPDX-License-Identifier: GPL-3.0-only
 * Browser-side native Matroska -> fragmented MP4, copied H264 samples.
 * G711 is decoded locally by Web Audio. No camera remux process, encoder,
 * frame buffer or extra live stream. ISO boxes follow src/qc5_mp4.c.
 */
(function(root){
'use strict';
const MAX=64*1024*1024,MAXAU=786944,MAXTIME=900000;
function fail(){throw Error('Invalid or unsupported native recording');}
function element(bytes,at,end){
 if(at>=end)fail();let n=1,bit=128;while(!(bytes[at]&bit)){n++;bit>>=1;if(n>4)fail();}
 if(at+n>=end)fail();let id=0;for(let i=0;i<n;i++)id=id*256+bytes[at++];
 n=1;bit=128;while(!(bytes[at]&bit)){n++;bit>>=1;if(n>8)fail();}if(at+n>end)fail();
 let value=bytes[at]& (bit-1),unknown=value===bit-1;at++;
 for(let i=1;i<n;i++){value=value*256+bytes[at];unknown=unknown&&bytes[at]===255;at++;}
 if(!unknown&&(!Number.isSafeInteger(value)||value>end-at))fail();
 return {id,start:at,end:unknown?end:at+value,unknown};
}
function integer(bytes,e){let n=0;if(e.unknown||e.end-e.start<1||e.end-e.start>8)fail();for(let i=e.start;i<e.end;i++)n=n*256+bytes[i];if(!Number.isSafeInteger(n))fail();return n;}
function ascii(bytes,e){if(e.unknown||e.end-e.start>32)fail();let s='';for(let i=e.start;i<e.end;i++)s+=String.fromCharCode(bytes[i]);return s;}
function children(bytes,parent,callback,depth=0){
 if(depth>8)fail();let count=0;
 for(let at=parent.start;at<parent.end;){if(++count>64)fail();const e=element(bytes,at,parent.end);if(e.unknown)fail();callback(e);at=e.end;}
}
function parse(input){
 const b=input instanceof Uint8Array?input:new Uint8Array(input);if(b.length<32||b.length>MAX)fail();
 const ebml=element(b,0,b.length);if(ebml.id!==0x1a45dfa3||ebml.unknown)fail();let doc='';children(b,ebml,e=>{if(e.id===0x4282)doc=ascii(b,e);});if(doc!=='matroska')fail();
 const segment=element(b,ebml.end,b.length);if(segment.id!==0x18538067||segment.end!==b.length)fail();
 let at=segment.start,cluster=null,width=0,height=0,avcc=null,tracks=0,scale=false,count=0,video=[],audio=[];
 while(at<segment.end){if(++count>200000)fail();let e=element(b,at,segment.end);
  if(e.id===0x1549a966){if(scale||e.unknown)fail();children(b,e,c=>{if(c.id===0x2ad7b1){if(scale||integer(b,c)!==1000000)fail();scale=true;}});at=e.end;continue;}
  if(e.id===0x1654ae6b){if(tracks||e.unknown)fail();children(b,e,c=>{
    if(c.id!==0xae)fail();let number=0,type=0,codec='',privateData=null,w=0,h=0,rate=0,channels=0;
    children(b,c,d=>{if(d.id===0xd7)number=integer(b,d);else if(d.id===0x83)type=integer(b,d);else if(d.id===0x86)codec=ascii(b,d);else if(d.id===0x63a2){if(d.end-d.start>600)fail();privateData=b.subarray(d.start,d.end);}
     else if(d.id===0xe0)children(b,d,f=>{if(f.id===0xb0)w=integer(b,f);else if(f.id===0xba)h=integer(b,f);});
     else if(d.id===0xe1)children(b,d,f=>{if(f.id===0x9f)channels=integer(b,f);else if(f.id===0xb5){if(f.end-f.start!==8)fail();rate=new DataView(b.buffer,b.byteOffset+f.start,8).getFloat64(0);}});
    });
    if(number===1&&!(tracks&1)&&type===1&&codec==='V_MPEG4/ISO/AVC'&&privateData&&((w===1280&&h===720)||(w===2304&&h===1296))){avcc=privateData;width=w;height=h;tracks|=1;}
    else if(number===2&&!(tracks&2)&&type===2&&codec==='A_MS/ACM'&&privateData&&privateData.length===18&&privateData[0]===6&&privateData[1]===0&&rate===16000&&channels===1){tracks|=2;}
    else fail();
   });at=e.end;continue;}
  if(e.id===0x1f43b675){cluster=null;at=e.start;continue;}
  if(e.id===0xe7){cluster=integer(b,e);if(cluster>MAXTIME)fail();at=e.end;continue;}
  if(e.id!==0xa3||e.unknown||cluster===null||!scale||tracks!==3||e.end-e.start<5)fail();
  const p=e.start,track=b[p]&127;if((b[p]!==0x81&&b[p]!==0x82)||(b[p+3]&0x7f))fail();
  let delta=b[p+1]*256+b[p+2];if(delta&32768)delta-=65536;const ms=cluster+delta;if(ms<0||ms>MAXTIME)fail();const data=b.subarray(p+4,e.end);
  if(track===1){
   if(data.length>MAXAU||video.length>=22500)fail();let pos=0,nals=0,idr=false;
   while(pos<data.length){if(pos+4>=data.length||++nals>128)fail();const n=data[pos]*16777216+data[pos+1]*65536+data[pos+2]*256+data[pos+3];pos+=4;if(!n||n>data.length-pos||(data[pos]&128))fail();const type=data[pos]&31;if(!type||type>=24)fail();if(type===5)idr=true;pos+=n;}
   const key=!!(b[p+3]&128);if(key!==idr||(!video.length&&!key)||(video.length&&ms<=video[video.length-1].ms))fail();video.push({data,ms,key});
  }else{if(data.length>4096||audio.length>=90000||(audio.length&&ms<audio[audio.length-1].ms))fail();audio.push({data,ms});}
  at=e.end;
 }
 if(!video.length||!avcc||avcc.length<11||avcc[0]!==1||(avcc[4]&3)!==3||(avcc[5]&31)!==1)fail();
 let p=6,ns=avcc[p]*256+avcc[p+1];p+=2;if(ns<4||p+ns+3>avcc.length||(avcc[p]&31)!==7)fail();p+=ns;if(avcc[p++]!==1)fail();let np=avcc[p]*256+avcc[p+1];p+=2;if(!np||p+np!==avcc.length||(avcc[p]&31)!==8)fail();
 const origin=video[0].ms;let lastDuration=40;if(video.length>1)lastDuration=video[video.length-1].ms-video[video.length-2].ms;
 const duration=video[video.length-1].ms-origin+lastDuration;if(duration<=0||duration>MAXTIME)fail();
 for(let i=0;i<video.length;i++){let v=video[i];v.time=v.ms-origin;v.duration=i+1<video.length?video[i+1].ms-v.ms:lastDuration;if(v.duration<1||v.duration>2000)fail();}
 return {width,height,avcc,video,audio,origin,duration};
}
const u8=n=>new Uint8Array([n]),u16=n=>new Uint8Array([n>>>8,n]),u32=n=>new Uint8Array([n>>>24,n>>>16,n>>>8,n]),u64=n=>join(u32(Math.floor(n/4294967296)),u32(n>>>0));
function text(s){return new Uint8Array(Array.from(s,c=>c.charCodeAt(0)));}
function join(...items){const n=items.reduce((a,b)=>a+b.length,0),out=new Uint8Array(n);let at=0;for(const item of items){out.set(item,at);at+=item.length;}return out;}
function box(name,...items){const body=join(...items);return join(u32(body.length+8),text(name),body);}
function full(name,flags,...items){return box(name,u32(flags),...items);}
const zero=n=>new Uint8Array(n),matrix=()=>join(u32(65536),zero(12),u32(65536),zero(12),u32(0x40000000));
function initialization(m){
 const avc1=box('avc1',zero(6),u16(1),zero(16),u16(m.width),u16(m.height),u32(0x480000),u32(0x480000),u32(0),u16(1),zero(32),u16(24),u16(65535),box('avcC',m.avcc));
 const stbl=box('stbl',full('stsd',0,u32(1),avc1),full('stts',0,u32(0)),full('stsc',0,u32(0)),full('stsz',0,u32(0),u32(0)),full('stco',0,u32(0)));
 const minf=box('minf',full('vmhd',1,zero(8)),box('dinf',full('dref',0,u32(1),full('url ',1))),stbl);
 const mdia=box('mdia',full('mdhd',0,u32(0),u32(0),u32(90000),u32(m.duration*90),u16(0x55c4),u16(0)),full('hdlr',0,u32(0),text('vide'),zero(12),text('QC5 video\0')),minf);
 const trak=box('trak',full('tkhd',7,u32(0),u32(0),u32(1),u32(0),u32(m.duration),zero(8),u16(0),u16(0),u16(0),u16(0),matrix(),u32(m.width*65536),u32(m.height*65536)),mdia);
 return join(box('ftyp',text('iso6'),u32(1),text('iso6isommp41dash')),box('moov',full('mvhd',0,u32(0),u32(0),u32(1000),u32(m.duration),u32(65536),u16(256),zero(10),matrix(),zero(24),u32(2)),trak,box('mvex',full('trex',0,u32(1),u32(1),u32(3600),u32(0),u32(0)))));
}
function fragment(v,sequence){
 function moof(offset){return box('moof',full('mfhd',0,u32(sequence)),box('traf',full('tfhd',0x20000,u32(1)),full('tfdt',0x1000000,u64(v.time*90)),full('trun',0x701,u32(1),u32(offset),u32(v.duration*90),u32(v.data.length),u32(v.key?0x02000000:0x01010000))));}
 const first=moof(0);return join(moof(first.length+8),u32(v.data.length+8),text('mdat'));
}
function mp4Parts(m){const parts=[initialization(m)];m.video.forEach((v,i)=>parts.push(fragment(v,i+1),v.data));return parts;}
function decodeALaw(value){value^=85;let n=(value&15)<<4,segment=(value>>4)&7;n=segment===0?n+8:segment===1?n+264:(n+264)<<(segment-1);return (value&128?n:-n)/32768;}
function pcm(m){
 const samples=Math.ceil(m.duration*16);if(samples>14400000)fail();const result=new Float32Array(samples);let previousEnd=null;
 // Matroska timecodes use ms. A 1000-sample block spans 62.5 ms at 16 kHz.
 // Keep a sample clock through rounding noise, preserving actual gaps.
 for(const a of m.audio){
  let at=(a.ms-m.origin)*16;
  if(previousEnd!==null){
   if(Math.abs(at-previousEnd)<16)at=previousEnd;
   if(at<previousEnd)fail();
  }
  // The recorder can finish with an audio block after the last H.264
  // frame. Timestamps are ordered, so none of that tail is audible
  // within the video timeline. Clip only the browser's PCM buffer.
  if(at>=samples)break;
  previousEnd=at+a.data.length;
  const n=Math.min(a.data.length,samples-at);
  for(let i=Math.max(0,-at);i<n;i++)result[at+i]=decodeALaw(a.data[i]);
 }
 return result;
}
function audioPlayer(video){
 const Context=root.AudioContext||root.webkitAudioContext;let context=Context?new Context():null,buffer=null,source=null,base=0,offset=0,interval=null;
 const gain=context?context.createGain():null;if(gain){gain.connect(context.destination);context.resume().catch(()=>{});}
 function stop(){if(source){try{source.stop();}catch(e){}source.disconnect();source=null;}}
 function volume(){if(gain)gain.gain.value=video.muted?0:video.volume;}
 function start(){stop();if(!context||!buffer||video.paused||video.seeking||video.ended||video.currentTime>=buffer.duration)return;volume();context.resume().then(()=>{if(!context||video.paused||video.seeking||source)return;source=context.createBufferSource();source.buffer=buffer;source.playbackRate.value=video.playbackRate;source.connect(gain);offset=video.currentTime;base=context.currentTime;source.start(0,offset);}).catch(()=>{});}
 const handlers={playing:start,pause:stop,seeking:stop,seeked:start,ratechange:start,volumechange:volume,ended:stop};for(const [name,fn] of Object.entries(handlers))video.addEventListener(name,fn);
 interval=setInterval(()=>{if(source&&context&&Math.abs(video.currentTime-(offset+(context.currentTime-base)*video.playbackRate))>.12)start();},500);
 return {load(m){if(!context)return;const decoded=pcm(m);buffer=context.createBuffer(1,decoded.length,16000);buffer.getChannelData(0).set(decoded);},close(){stop();clearInterval(interval);for(const [name,fn] of Object.entries(handlers))video.removeEventListener(name,fn);buffer=null;if(context)context.close().catch(()=>{});context=null;}};
}
const api={maxBytes:MAX,parse,mp4Parts,pcm,audioPlayer};if(typeof module==='object'&&module.exports)module.exports=api;else root.QC5RecordedMedia=api;
})(typeof window==='object'?window:globalThis);
