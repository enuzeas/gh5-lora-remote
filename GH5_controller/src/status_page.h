#pragma once
// ============================================================
// 휴대폰 상태 화면 HTML (보기 전용). 인터넷 없이 열리도록 외부 파일을 쓰지 않는다
// ============================================================

static const char STATUS_PAGE[] = R"HTML(<!DOCTYPE html>
<html lang="ko">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<link rel="icon" href="data:,">
<title>GH5 상태</title>
<style>
*{box-sizing:border-box}
body{margin:0;padding:12px;background:#111;color:#eee;font:16px/1.4 system-ui,sans-serif}
header{display:flex;justify-content:space-between;align-items:baseline;gap:12px}
h1{margin:0;font-size:22px}
#info{color:#bbb}
#notice{margin:10px 0 0;padding:10px 12px;border-radius:8px;background:#7a4b00;font-weight:600}
#notice.bad{background:#b3261e}
#grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(160px,1fr));gap:10px;margin:12px 0 0;padding:0;list-style:none}
#grid.old{opacity:.4}
li{padding:10px 12px;border:2px solid #444;border-radius:10px;background:#1d1d1d}
li b{display:block;font-size:24px;line-height:1.25}
li small{display:block;color:#bbb;font-size:14px}
li.rec{border-color:#ff5449;background:#3b1210}
li.warn{border-color:#ffb300;background:#3a2a00}
li.bad{border-color:#fff;background:#b3261e}
li.bad small,li.rec small,li.warn small{color:#eee}
.time{font-size:20px;font-variant-numeric:tabular-nums}
mark{padding:0 4px;border-radius:4px;background:#ffb300;color:#111;font-weight:700}
#diff{margin:10px 0 0;color:#ffcf66}
h2{margin:20px 0 6px;font-size:16px}
#log{margin:0;padding:0;list-style:none;font-size:14px}
#log li{display:flex;gap:10px;padding:6px 0;border:0;border-top:1px solid #333;border-radius:0;background:none}
#log time{color:#bbb;font-variant-numeric:tabular-nums}
#log li.alarm{color:#ff8a80;font-weight:600}
</style>
</head>
<body>
<header><h1 id="total">GH5 상태</h1><span id="info"></span></header>
<p id="notice" role="status">조종기에 연결하는 중</p>
<p id="diff" hidden></p>
<ul id="grid"></ul>
<section id="history" hidden><h2>사건 기록</h2><ol id="log"></ol></section>
<script>
const VIEW={
 rec:['● REC','rec'],standby:['대기',''],stopped:['녹화 멈춤!','bad'],
 usbLost:['USB 끊김!','bad'],lost:['무선 끊김','bad'],
 recUnknown:['REC 확인 불가','warn'],noUsb:['카메라 없음','warn']};
const STALE_MS=5000,OLD_S=10;
const $=id=>document.getElementById(id);
const LIVE=['rec','standby','stopped','recUnknown'];
const SETTINGS=[
 ['iso','ISO',v=>'ISO '+(v===65535?'AUTO':v)],
 ['shutter','셔터',v=>'1/'+v],
 ['iris','조리개',v=>'F'+(v/10).toFixed(1)],
 ['wb','색온도',v=>v===1?'WB AUTO':v===2?'WB PRESET':v*100+'K']];
let lastOk=0,data=null,bootAt=0,lastNow=0;
const el=(tag,text)=>{const e=document.createElement(tag);e.textContent=text;return e};
const pad=n=>String(n).padStart(2,'0');
const duration=s=>pad(Math.floor(s/3600))+':'+pad(Math.floor(s/60)%60)+':'+pad(s%60);
const clock=ms=>{const d=new Date(ms);return [d.getHours(),d.getMinutes(),d.getSeconds()].map(pad).join(':')};
// 다수와 값이 다른 카메라 번호. 다수를 정할 수 없으면 모두
function different(cams,key){
 const known=cams.filter(c=>LIVE.includes(c.state)&&c[key]),count=new Map();
 known.forEach(c=>count.set(c[key],(count.get(c[key])||0)+1));
 if(count.size<2)return [];
 const max=Math.max(...count.values()),top=[...count.keys()].filter(v=>count.get(v)===max);
 return known.filter(c=>top.length>1||c[key]!==top[0]).map(c=>c.id);
}
function exposure(c,diff){
 const line=el('small','');
 SETTINGS.filter(([key])=>c[key]).forEach(([key,,show],i)=>{
  if(i)line.append(' · ');
  line.append(diff[key].includes(c.id)?el('mark',show(c[key])):show(c[key]));
 });
 return line;
}
function describe(from,to){
 const now=VIEW[to][0];
 if(to==='lost')return from==='rec'?'무선 끊김 (녹화 중)':'무선 끊김';
 if(from==='unused')return '연결됨: '+now;
 if(from==='lost')return '무선 다시 연결: '+now;
 if(to==='rec')return from==='recUnknown'?'녹화 확인됨':'녹화 시작';
 if(to==='noUsb')return '카메라 USB 끊김';
 if(to==='standby')return {rec:'녹화 정지',noUsb:'카메라 연결됨'}[from]||'대기로 바뀜';
 return now;
}
function logItem([ms,id,from,to]){
 const li=el('li',''),isAlarm=['stopped','usbLost','lost'].includes(to);
 li.className=isAlarm?'alarm':'';
 li.append(el('time',clock(bootAt+ms)),el('span','C'+id),el('span',describe(from,to)));
 return li;
}
// 조종기에는 시계가 없어 휴대폰 시계로 바꾼다. 가장 빨리 도착한 응답이 가장 정확하다
function syncClock(){
 const at=Date.now()-data.now;
 if(!bootAt||data.now<lastNow||at<bootAt)bootAt=at;
 lastNow=data.now;
}
function card(c,diff){
 const [text,kind]=VIEW[c.state],li=el('li','');
 li.className=kind;
 li.append(el('span','C'+c.id),el('b',text));
 if(c.state==='rec'){
  const time=el('span',duration(c.recS)+(c.recExact?'':' 이상'));
  time.className='time';
  li.append(time);
 }
 if(c.state==='lost'){
  if(c.alert)li.append(el('small','녹화 중이던 카메라'));
  li.append(el('small','마지막 응답 '+c.age+'초 전'));
  return li;
 }
 if(LIVE.includes(c.state))li.append(exposure(c,diff));
 li.append(el('small','신호 '+c.rssi+'dBm'+(c.age>=OLD_S?' · '+c.age+'초 전 값':'')));
 return li;
}
function draw(){
 const cams=data.cameras.filter(c=>c.state!=='unused');
 const diff=Object.fromEntries(SETTINGS.map(([key])=>[key,different(cams,key)]));
 const summary=SETTINGS.filter(([key])=>diff[key].length).map(([key,name])=>name+' '+diff[key].map(id=>'C'+id).join(', '));
 $('total').textContent='녹화 '+cams.filter(c=>c.state==='rec').length+' / '+cams.length+'대';
 $('info').textContent=data.battery<0?'':'조종기 '+data.battery+'%';
 $('diff').textContent='설정 다름: '+summary.join(' / ');
 $('diff').hidden=!summary.length;
 $('grid').replaceChildren(...cams.map(c=>card(c,diff)));
 $('log').replaceChildren(...data.events.map(logItem));
 $('history').hidden=!data.events.length;
}
function notice(){
 const isStale=!data||Date.now()-lastOk>STALE_MS;
 let text='';
 if(!data)text='조종기에 연결하는 중';
 else if(isStale)text='조종기와 연결 끊김. 아래는 마지막으로 받은 상태입니다';
 else if(data.busy)text='무선 혼잡. 상태가 늦을 수 있습니다';
 else if(data.cameras.every(c=>c.state==='unused'))text='응답한 카메라가 없습니다';
 const n=$('notice');
 if(n.textContent!==text)n.textContent=text;
 n.hidden=!text;
 n.className=data&&isStale?'bad':'';
 $('grid').className=isStale?'old':'';
}
async function poll(){
 const stop=new AbortController(),timer=setTimeout(()=>stop.abort(),3000);
 try{
  const r=await fetch('/status',{cache:'no-store',signal:stop.signal});
  if(!r.ok)throw new Error(r.status);
  data=await r.json();
  lastOk=Date.now();
  syncClock();
  draw();
 }catch(e){console.warn('status',e)}
 clearTimeout(timer);
 notice();
 setTimeout(poll,1000);
}
setInterval(notice,1000);
document.addEventListener('visibilitychange',notice);
poll();
</script>
</body>
</html>
)HTML";
