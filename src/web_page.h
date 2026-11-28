#pragma once
static const char kPage[] = R"HTML(<!doctype html><html lang="zh"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>角度牌设置</title>
<style>body{font:16px system-ui;max-width:420px;margin:0 auto;padding:16px;background:#14161a;color:#eee}
section{background:#20242b;border-radius:12px;padding:14px;margin:14px 0}h2{font-size:16px;margin:0 0 10px}
input,button{font:inherit;box-sizing:border-box;width:100%;padding:10px;margin:5px 0;border-radius:8px;border:0}
button{background:#ffb020;font-weight:600}input[type=checkbox]{width:auto;margin-right:8px}
canvas{width:100%;background:#000;image-rendering:pixelated;border-radius:6px}#a{font-size:44px;font-weight:700}
small{color:#9aa}</style><div id="a">--</div><div id="m"></div>
<section><h2>滚动文字</h2><input id="t" maxlength="40" placeholder="今天也要上墙！"><canvas id="c" width="128" height="16"></canvas>
<button onclick="sendText()">显示</button><small>中文、英文、表情都可以；留空则只显示角度。</small></section>
<section><h2>亮度</h2><input id="b" type="range" min="5" max="160" onchange="post('/brightness','v='+this.value)"></section>
<section><h2>校准</h2><small>先用水平仪量出墙面真实角度（竖直=0，悬出为正），墙停稳、没人时再按。</small>
<input id="k" type="number" step="0.1" min="-30" max="90" placeholder="真实角度"><label><input id="r" type="checkbox">方向反了（墙变陡，数字却变小）</label>
<button onclick="cal()">校准</button></section>
<script>
const $=i=>document.getElementById(i);const say=s=>$('m').textContent=s;
async function post(u,b){const r=await fetch(u,{method:'POST',body:b,headers:{'Content-Type':'application/x-www-form-urlencoded'}});say(await r.text())}
function draw(){const c=$('c'),g=c.getContext('2d',{willReadFrequently:true}),f='bold 15px sans-serif',s=$('t').value;
g.font=f;const w=s?Math.min(512,Math.ceil(g.measureText(s).width)+2):0;c.width=Math.max(w,64);g.font=f;g.fillStyle='#fff';g.textBaseline='middle';g.fillText(s,1,8.5);return w}
$('t').oninput=draw;
function sendText(){const w=draw();let h='';if(w){const d=$('c').getContext('2d').getImageData(0,0,w,16).data;
for(let x=0;x<w;x++){let v=0;for(let y=0;y<16;y++){const i=(y*w+x)*4;if(d[i+3]*Math.max(d[i],d[i+1],d[i+2])/255>110)v|=1<<y}h+=v.toString(16).padStart(4,'0')}}post('/banner','h='+h)}
function cal(){if($('k').value==='')return say('请先填真实角度');post('/calibrate','known='+$('k').value+'&rev='+($('r').checked?1:0))}
let first=1;setInterval(async()=>{try{const s=await(await fetch('/status')).json();$('a').textContent=s.ok?(s.t/10).toFixed(1)+'°':'无信号';
if(first){$('b').value=s.b;$('r').checked=s.r;first=0}}catch(e){$('a').textContent='已断开'}},500);
</script></html>)HTML";
