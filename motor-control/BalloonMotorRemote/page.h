#pragma once
static const char page[] PROGMEM = R"HTML(<!doctype html>
<html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>气球腕带 · 电机遥控</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#eaf2ef;color:#173934;font:17px system-ui,sans-serif}
main{max-width:530px;margin:5vh auto;padding:26px}header{display:flex;align-items:center;justify-content:space-between}
h1{font-size:30px;letter-spacing:-1px}#status{font-size:15px}section{background:#fff;border-radius:22px;padding:25px;margin:16px 0}
label{display:flex;align-items:baseline;justify-content:space-between;font-weight:650}output{font-size:23px;font-variant-numeric:tabular-nums}
input{width:100%;accent-color:#107968;margin:18px 0 4px;height:32px}.row{display:flex;gap:12px}
button{font:inherit;font-weight:650;cursor:pointer;border:0;border-radius:16px;padding:16px;flex:1;color:#123d34;background:#ffd28d}
button small{display:block;font-size:13px;margin-top:5px;font-weight:500}#cw{background:#a3dfc9}#stop{background:#24453e;color:white;width:100%;margin-top:12px}
button:disabled{opacity:.48}p{font-size:14px;line-height:1.6}#btn{font-weight:650;margin:0 0 6px}
#reset{background:none;border:0;padding:0;color:#107968;font-size:14px;text-decoration:underline;flex:none}
</style>
<main><header><h1>腕带电机遥控</h1><span id="status" role="status">连接中…</span></header>
<section><label for="speed">速度 · PWM <output id="sv">40%</output></label>
<input id="speed" type="range" min="1" max="100" value="40">
<label for="duration" style="margin-top:22px">每次转动（0–25 秒） <output id="tv">0.5 秒</output></label>
<input id="duration" type="range" min="0" max="25000" step="100" value="500"></section>
<p>100% 为全占空比。3 V 电机只在额定 3.0 V 电机电源下测试满速。</p>
<div class="row"><button id="cw" disabled>↻ 顺时针<small>升起</small></button>
<button id="ccw" disabled>↺ 逆时针<small>降落</small></button></div>
<button id="stop">■ 立即停止</button><p id="message" role="status">选好时长，按一次方向键，电机到时自动停止。</p>
<section><p id="btn">腕带按钮</p>
<p>第 1 次按：顺时针（和原来的按钮一样）。第 2 次按：逆时针，转回同样的时长。按钮使用上面设定的速度和时长。</p>
<button id="reset">气球已回到起点？重置按钮</button></section></main>
<script>
const el=id=>document.getElementById(id);
let sending=false,online=false,dir=0,src='none',next='cw',synced=false,refreshId=0,saveTimer=0;
function labels(){el('sv').textContent=el('speed').value+'%';el('tv').textContent=(el('duration').value/1000).toFixed(1)+' 秒';}
function draw(){el('cw').disabled=el('ccw').disabled=sending||!online||dir!==0;
el('status').textContent=!online?'未连接':dir===0?'已连接 · 待机':(dir===-1?'顺时针转动中':'逆时针转动中')+(src==='button'?'（按钮）':'');
el('btn').textContent='腕带按钮 · 下一次按：'+(next==='cw'?'↻ 顺时针':'↺ 逆时针转回');}
function saveSoon(){labels();clearTimeout(saveTimer);saveTimer=setTimeout(()=>fetch('/settings',{method:'POST',
body:new URLSearchParams({speed:el('speed').value,ms:el('duration').value})}).catch(()=>{}),300);}
el('speed').oninput=saveSoon;el('duration').oninput=saveSoon;
async function state(){const id=++refreshId; const controller=new AbortController(); const timer=setTimeout(()=>controller.abort(),2200); try{const r=await fetch('/state',{cache:'no-store',signal:controller.signal});
if(!r.ok)throw Error();const v=await r.json();if(id!==refreshId)return;dir=v.dir;src=v.src;next=v.next;online=true;
if(!synced){el('speed').value=v.speed;el('duration').value=v.ms;labels();synced=true;}}
catch{if(id!==refreshId)return;online=false;}finally{clearTimeout(timer);}draw();}
async function action(which){sending=true;draw();try{const stop=which==='stop',reset=which==='reset';
const ms=el('duration').value; const r=await fetch(stop?'/stop':reset?'/reset':'/move',{method:'POST',
body:stop||reset?null:new URLSearchParams({dir:which==='cw'?'up':'down',speed:el('speed').value,ms})});
el('message').textContent=!r.ok?'电机正在转动，等它停下再试。':stop?'已发出停止指令。':reset?'按钮已重置，下一次按为顺时针。':ms==='0'?'时长为 0 秒，电机保持停止。':'指令已接收，到时自动停止。';}
catch{el('message').textContent='连接中断，请检查腕带 Wi-Fi。';}
finally{await state();sending=false;draw();}}
for(const k of ['cw','ccw','stop','reset'])el(k).onclick=()=>action(k);
async function poll(){await state();setTimeout(poll,dir?300:700);} poll();
</script></html>)HTML";
