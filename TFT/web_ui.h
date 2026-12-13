#pragma once
#include <pgmspace.h>

const char WEB_UI_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Ga3fr El3omda</title>
<style>
  :root{
    --bg:#08182E; --panel:#102848; --sky:#38BDF8; --cyan:#87FFFF;
    --green:#00C853; --red:#D00020; --muted:#204D6B; --gold:#FFD400;
    --graybg:#424442; --graybd:#A8AAAC;
  }
  *{box-sizing:border-box;user-select:none;-webkit-tap-highlight-color:transparent;font-family:'Segoe UI',Arial,sans-serif}
  body{margin:0;background:#040d1a;color:#fff;display:flex;justify-content:center;align-items:center;min-height:100vh;padding:12px}
  .app{width:100%;max-width:900px;min-height:560px;background:var(--bg);border:2px solid var(--sky);border-radius:14px;position:relative;display:flex;flex-direction:column;box-shadow:0 12px 40px rgba(0,0,0,.7);overflow-x:hidden}
  .navbar{min-height:54px;background:var(--sky);border-bottom:2px solid #fff;display:flex;align-items:center;padding:6px 12px;gap:8px;flex-shrink:0}
  .nav-btn{width:42px;height:38px;background:var(--bg);border:1.5px solid #fff;border-radius:8px;color:#fff;font-weight:700;font-size:19px;display:flex;align-items:center;justify-content:center;cursor:pointer;flex-shrink:0}
  .nav-btn.disabled{background:var(--muted);color:var(--sky);cursor:default}
  .dot{width:16px;height:16px;border-radius:50%;border:1.5px solid #fff;background:var(--red);flex-shrink:0}
  .nav-center{flex:1;display:flex;align-items:center;justify-content:center;min-width:0;padding:0 4px}
  .nav-title{color:var(--bg);font-weight:800;font-size:clamp(16px,2.5vw,22px);white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
  .nav-pill{width:100%;max-width:270px;background:var(--bg);border:1.5px solid #fff;border-radius:8px;display:flex;flex-direction:column;align-items:center;justify-content:center;padding:4px 10px}
  .nav-pill-txt{font-size:12px;font-weight:700;color:#fff;line-height:1.2}
  .nav-bar-bg{width:100%;height:5px;background:var(--muted);border-radius:3px;margin-top:4px;overflow:hidden}
  .nav-bar-fg{height:100%;background:var(--green);transition:width .1s}
  .home-btn{width:48px;height:38px;background:var(--bg);border:1.5px solid #fff;border-radius:8px;color:#fff;font-size:20px;display:flex;align-items:center;justify-content:center;cursor:pointer;flex-shrink:0}
  .gear-btn{width:40px;height:38px;background:var(--bg);border:1.5px solid #fff;border-radius:8px;color:#fff;font-size:18px;display:flex;align-items:center;justify-content:center;cursor:pointer;flex-shrink:0}
  .team-btn{height:36px;padding:0 12px;background:var(--gold);border:1.5px solid #fff;border-radius:8px;color:var(--bg);font-weight:800;font-size:13px;display:flex;align-items:center;justify-content:center;cursor:pointer;white-space:nowrap;flex-shrink:0}
  .body{flex:1;display:flex;padding:14px;gap:14px;min-height:0;position:relative}
  /* Welcome */
  .welcome{width:100%;display:flex;padding:8px;gap:20px;align-items:center;justify-content:center}
  .w-img{flex:1.15;max-width:420px;aspect-ratio:310/300;border:2px solid var(--sky);border-radius:10px;overflow:hidden;background:var(--panel)}
  .w-img img{width:100%;height:100%;object-fit:cover;display:block}
  .w-right{flex:1;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:18px;padding:10px;border-left:2px solid var(--panel)}
  .w-title{width:160px;max-width:100%;height:auto;object-fit:contain}
  .btn-gold{width:100%;max-width:240px;padding:13px 16px;background:var(--gold);border:2px solid #FFF080;border-radius:16px;color:var(--bg);font-weight:800;font-size:18px;cursor:pointer;text-align:center}
  .btn-join{width:100%;max-width:240px;padding:15px 16px;background:var(--green);border:2px solid #87F080;border-radius:18px;color:#fff;font-weight:800;font-size:21px;cursor:pointer;text-align:center}
  /* Main Sidebar + Content */
  .sidebar{width:120px;display:flex;flex-direction:column;align-items:center;justify-content:space-evenly;gap:12px;flex-shrink:0}
  .c-btn{width:76px;height:76px;border-radius:50%;background:var(--panel);border:2px solid var(--sky);color:#fff;font-size:12px;font-weight:700;display:flex;flex-direction:column;align-items:center;justify-content:center;cursor:pointer;text-align:center;transition:all .15s;line-height:1.25}
  .c-btn.active{width:92px;height:92px;background:var(--sky);border-color:#fff;color:var(--bg);font-size:14px;font-weight:800}
  .content{flex:1;display:flex;flex-direction:column;gap:12px;min-width:0}
  .grid2x2{flex:1;display:grid;grid-template-columns:1fr 1fr;gap:12px}
  .card{background:var(--panel);border:1.5px solid var(--sky);border-radius:10px;padding:10px 14px;display:flex;flex-direction:column;justify-content:space-between;min-height:110px}
  .card.on{border-color:var(--green)}
  .card-hdr{text-align:center;color:var(--sky);font-weight:800;font-size:clamp(15px,2vw,19px);border-bottom:1px solid var(--sky);padding-bottom:6px;margin-bottom:6px}
  .meas-val{text-align:center;font-size:clamp(22px,3vw,30px);font-weight:800;color:#fff;margin:6px 0}
  .meas-unit{text-align:center;font-size:12px;color:var(--cyan)}
  .meas-rows{flex:1;display:flex;flex-direction:column;justify-content:space-evenly;gap:4px}
  .meas-row{display:flex;align-items:baseline;justify-content:space-between;padding:3px 2px}
  .meas-row+.meas-row{border-top:1px solid rgba(56,189,248,.25);padding-top:6px}
  .meas-lbl{color:var(--cyan);font-weight:700;font-size:clamp(13px,1.7vw,16px)}
  .meas-rval{color:#fff;font-weight:800;font-size:clamp(18px,2.4vw,24px)}
  .meas-runit{color:var(--cyan);font-size:12px;font-weight:700;margin-left:5px}
  .card-ctrl{display:flex;align-items:center;justify-content:space-between;padding:8px 4px}
  .toggle{width:84px;height:30px;border-radius:15px;background:var(--bg);border:1.5px solid var(--sky);position:relative;cursor:pointer;display:flex;align-items:center;padding:0 11px;font-size:12px;font-weight:800}
  .toggle.on{background:var(--green);border-color:#fff;justify-content:flex-start}
  .toggle:not(.on){justify-content:flex-end}
  .toggle::after{content:'';width:22px;height:22px;border-radius:50%;background:#fff;position:absolute;top:2.5px;transition:all .15s}
  .toggle.on::after{right:3px}
  .toggle:not(.on)::after{left:3px}
  .arrow-btn{width:38px;height:32px;display:flex;align-items:center;justify-content:center;cursor:pointer;font-size:22px;color:#fff;font-weight:900;background:var(--bg);border:1px solid var(--sky);border-radius:8px}
  .ph-row{display:flex;justify-content:space-around;align-items:center;flex:1;padding:6px 0}
  .ph-item{display:flex;flex-direction:column;align-items:center;gap:6px;cursor:pointer;padding:4px 10px;border-radius:8px}
  .ph-box{width:30px;height:30px;border-radius:7px;background:var(--bg);border:1.5px solid var(--sky);display:flex;align-items:center;justify-content:center;font-size:17px;font-weight:900;color:#fff}
  .ph-box.chk{background:var(--green);border-color:#fff}
  .ph-lbl{font-size:16px;font-weight:800;color:var(--cyan)}
  .ph-item.chk .ph-lbl{color:#fff}
  .bottom-row{min-height:46px;display:flex;gap:12px;flex-shrink:0}
  .btn-green,.btn-red{flex:1;min-height:44px;border-radius:10px;color:#fff;font-weight:800;font-size:15px;cursor:pointer;display:flex;align-items:center;justify-content:center;padding:8px 12px;text-align:center}
  .btn-green{background:var(--green);border:1.5px solid #87F080}
  .btn-red{background:var(--red);border:1.5px solid #FBCECE}
  /* Subpages & Settings */
  .subpage{width:100%;display:flex;flex-direction:column;gap:12px;min-height:0}
  .plot-box{flex:1.4;min-height:220px;background:var(--panel);border:1.5px solid var(--sky);border-radius:10px;padding:10px 12px;display:flex;flex-direction:column;position:relative}
  .plot-hdr{display:flex;justify-content:space-between;align-items:center;font-size:13px;color:var(--cyan);font-weight:700;margin-bottom:6px;gap:8px}
  .pwm-pill{padding:3px 12px;border-radius:8px;font-size:12px;font-weight:800;color:#fff;cursor:pointer;border:1.5px solid var(--sky);background:var(--muted)}
  .pwm-pill.on{background:var(--green);border-color:#87F080}
  .slider-box.disabled{opacity:.45;pointer-events:none;border-color:var(--muted)}
  canvas{width:100%;flex:1;min-height:170px;display:block;background:#071324;border-radius:6px}
  .sliders-row{display:flex;gap:12px;flex-shrink:0}
  .slider-box{flex:1;background:var(--panel);border:1.5px solid var(--sky);border-radius:10px;padding:10px 14px;display:flex;flex-direction:column;gap:10px}
  .slider-top{display:flex;justify-content:space-between;font-size:14px;font-weight:700}
  .slider-top span:first-child{color:var(--cyan)}
  input[type=range]{width:100%;height:28px;accent-color:var(--green);cursor:pointer;margin:0;touch-action:none}
  .set-top{flex:1;display:flex;gap:12px;min-height:0}
  .set-bot{display:flex;gap:12px;align-items:stretch;flex-shrink:0}
  .seq-card{flex:0.85;min-width:190px}
  .seq-svg{width:118px;height:118px;display:block;margin:4px auto}
  .ramp-pill{text-align:center;font-size:12px;font-weight:700;color:var(--cyan);background:var(--bg);border:1px solid var(--muted);border-radius:6px;padding:5px 8px;margin-top:6px}
  .step-ctrl{display:flex;align-items:center;justify-content:space-between;padding:8px 10px;flex:1}
  .step-btn{width:50px;height:44px;background:var(--bg);border:1.5px solid var(--sky);border-radius:8px;color:#fff;font-size:20px;font-weight:800;cursor:pointer}
  /* Scope */
  .scope-wrap{width:100%;display:flex;gap:12px;min-height:0}
  .scope-left{flex:2.1;min-height:260px;background:var(--panel);border:1.5px solid var(--sky);border-radius:10px;padding:10px 12px;display:flex;flex-direction:column;position:relative}
  .scope-right{flex:1;min-width:185px;display:flex;flex-direction:column;gap:10px}
  .scope-info{flex:1.8;background:var(--panel);border:1.5px solid var(--sky);border-radius:10px;padding:10px 12px;display:flex;flex-direction:column;justify-content:space-around;gap:6px;font-size:13px}
  .scope-row{display:flex;justify-content:space-between;border-bottom:1px solid rgba(56,189,248,.18);padding-bottom:3px}
  .scope-row span:first-child{color:var(--cyan)}
  .scope-row span:last-child{font-weight:700}
  .scope-ph{flex:1;background:var(--panel);border:1.5px solid var(--sky);border-radius:10px;padding:10px;display:flex;flex-direction:column;align-items:center;justify-content:space-around;gap:8px}
  .led{width:22px;height:22px;border-radius:50%;border:1.5px solid #fff;background:var(--red)}
  .led.on{background:var(--green)}
  /* Surprise / Team */
  .surp-wrap{width:100%;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:14px;padding:6px}
  .king-txt{color:var(--gold);font-weight:900;font-size:clamp(20px,3.5vw,28px);text-align:center}
  .photo-frame{width:100%;max-width:480px;border:2px solid var(--gold);border-radius:10px;overflow:hidden;background:var(--panel)}
  .photo-frame img{width:100%;height:auto;display:block}
  .team-strip{width:100%;max-width:520px;min-height:48px;background:var(--panel);border:2px solid var(--gold);border-radius:12px;display:flex;align-items:center;justify-content:space-between;padding:8px 16px;font-weight:800;font-size:clamp(13px,2.4vw,17px);text-align:center}
  .gold-dot{width:9px;height:9px;border-radius:50%;background:var(--gold);flex-shrink:0}
  /* Toast */
  .toast{position:fixed;left:50%;top:50%;transform:translate(-50%,-50%);width:min(320px,88vw);background:var(--graybg);border:2px solid var(--graybd);border-radius:12px;padding:14px 16px;display:none;align-items:center;gap:12px;box-shadow:0 8px 28px rgba(0,0,0,.75);z-index:50}
  .toast.show{display:flex}
  .toast-ico{width:36px;height:36px;border-radius:50%;background:var(--red);border:1.5px solid #FBCECE;color:#fff;font-weight:900;font-size:20px;display:flex;align-items:center;justify-content:center;flex-shrink:0}
  .toast-err{color:#FBCECE;font-size:11px;font-weight:800}
  .toast-msg{color:#fff;font-size:16px;font-weight:800}

  /* Responsive Mobile Layout */
  @media (max-width:680px){
    body{padding:0;align-items:stretch}
    .app{min-height:100dvh;height:100dvh;border-radius:0;border-left:none;border-right:none;overflow-y:auto}
    .navbar{min-height:44px;padding:4px 8px;gap:5px}
    .body{flex-direction:column;padding:6px 8px;gap:6px}
    .welcome{flex-direction:column;gap:8px;padding:2px}
    .w-img{width:100%;max-width:210px}
    .w-right{width:100%;border-left:none;border-top:2px solid var(--panel);padding:8px 4px 2px;gap:8px}
    .w-title{width:115px}
    .btn-gold{padding:9px 12px;font-size:15px}
    .btn-join{padding:10px 12px;font-size:17px}
    .sidebar{width:100%;flex-direction:row;justify-content:space-around;gap:6px}
    .c-btn{width:54px;height:54px;font-size:10px}
    .c-btn.active{width:64px;height:64px;font-size:11px}
    .content{gap:6px}
    .grid2x2{grid-template-columns:1fr 1fr;gap:6px}
    .card{padding:6px 8px;min-height:74px}
    .card-hdr{font-size:13px;padding-bottom:3px;margin-bottom:3px}
    .meas-val{font-size:20px;margin:2px 0}
    .meas-rval{font-size:16px}
    .meas-lbl{font-size:12px}
    .meas-row+.meas-row{padding-top:3px}
    .card-ctrl{padding:4px 2px}
    .toggle{width:72px;height:26px;font-size:11px;padding:0 9px}
    .toggle::after{width:18px;height:18px;top:2.5px}
    .arrow-btn{width:32px;height:28px;font-size:18px}
    .bottom-row{min-height:38px;gap:6px}
    .btn-green,.btn-red{min-height:38px;font-size:13px;padding:6px 8px}
    .subpage{gap:6px;flex:1}
    .sliders-row,.set-top,.set-bot,.scope-wrap{flex-direction:column;gap:6px}
    .plot-box{min-height:140px;padding:6px 8px}
    .slider-box{padding:6px 10px;gap:4px}
    .slider-top{font-size:12px}
    input[type=range]{height:22px}
    .seq-card,.scope-right{min-width:0;width:100%;gap:6px}
    .seq-svg{width:84px;height:84px;margin:0 auto}
    .ramp-pill{padding:3px 6px;margin-top:4px;font-size:11px}
    .set-bot .btn-green,.set-bot .btn-red{min-height:38px!important}
    .scope-left{min-height:150px;padding:6px 8px}
    .scope-info{padding:6px 10px;gap:3px;font-size:12px}
    .scope-ph{padding:6px;gap:4px}
    canvas{min-height:115px}
    .nav-btn,.home-btn,.gear-btn{width:34px;height:32px;font-size:15px}
    .team-btn{padding:0 8px;font-size:11px;height:30px}
  }
</style>
</head>
<body>
<div class="app" id="app">
  <div class="navbar" id="navbar" style="display:none">
    <div class="nav-btn" id="btnBack" onclick="goBack()">&lt;</div>
    <div class="nav-btn" id="btnFwd" onclick="goFwd()">&gt;</div>
    <div class="dot" id="uartDot"></div>
    <div class="nav-center" id="navCenter"><div class="nav-title" id="navTitle">Ga3fr El3omda</div></div>
    <div class="gear-btn" id="btnGear" style="display:none" onclick="navTo('ADV')">&#9881;</div>
    <div class="team-btn" id="btnTeam" style="display:none" onclick="navTo('TEAM')">Meet the Team</div>
    <div class="home-btn" onclick="navTo('WELCOME')">&#8962;</div>
  </div>
  <div class="body" id="body"></div>
  <div class="toast" id="toast">
    <div class="toast-ico">!</div>
    <div><div class="toast-err">ERROR</div><div class="toast-msg" id="toastMsg"></div></div>
  </div>
</div>

<script>
let S = {
  run3:false, run1:false, m3:0, m1:0, mask1:3,
  cfg3:[[80,10000],[80,10000],[100,1000],[100,1000]],
  cfg1:[[80,10000],[80,10000],[100,1000]],
  fout:50, dir:1, sstart:2, brake:2, vf:false, chop:false,
  van:0, vab:0, idc:0, vac:0, pin:0, pout:0,
  uart:false, usb:false, err:false, ramp:'IDLE', pct:0, rev:false, force:0
};
let page='WELCOME', tab='MEAS', hist=[], hIdx=-1, teamIdx=0, toastT=null;
const TEAMS = [
  "Yahia Hagag  -  Yousif Ahmed",
  "Norhan Hazem  -  Nada Elhenawy",
  "Yousif Waly  -  Yousif Elshyal",
  "Yasser Elbahrawy  -  Shrief Elkholy"
];

let ws, dragLockUntil=0, sendT=null, lastSendMs=0;
function connectWS(){
  try{
    ws = new WebSocket('ws://'+location.hostname+':81/');
    ws.onopen = () => { fetch('/state').then(r=>r.json()).then(d=>{ Object.assign(S,d); updateUI(); }).catch(()=>{}); };
    ws.onmessage = e => {
      if(e.data.startsWith('ERR:')){ showToast(e.data.slice(4)); return; }
      try{
        Object.assign(S, JSON.parse(e.data));
        updateUI();
      }catch(_){}
    };
    ws.onclose = () => setTimeout(connectWS, 1500);
  }catch(_){}
}
connectWS();

function send(cmd){
  if(ws && ws.readyState===1){ ws.send(cmd); return; }
  fetch('/cmd?c='+encodeURIComponent(cmd)).then(r=>r.json()).then(d=>{
    if(d.errMsg){ showToast(d.errMsg); return; }
    Object.assign(S, d); updateUI();
  }).catch(()=>{});
}
function sendThrottled(cmd){
  const now=Date.now();
  clearTimeout(sendT);
  if(now-lastSendMs>=70){ lastSendMs=now; send(cmd); }
  else { sendT=setTimeout(()=>{ lastSendMs=Date.now(); send(cmd); }, 70-(now-lastSendMs)); }
}
setInterval(()=>{
  if(!ws || ws.readyState!==1){
    fetch('/state').then(r=>r.json()).then(d=>{ Object.assign(S,d); updateUI(); }).catch(()=>{});
  }
}, 500);

function showToast(msg){
  document.getElementById('toastMsg').textContent = msg;
  document.getElementById('toast').classList.add('show');
  clearTimeout(toastT);
  toastT = setTimeout(()=>document.getElementById('toast').classList.remove('show'), 2000);
}

function navTo(p){
  if(p==='WELCOME'){ page=p; render(); return; }
  if(hist[hIdx]===p){ page=p; render(); return; }
  hist = hist.slice(0, hIdx+1);
  hist.push(p); hIdx = hist.length-1;
  page = p; render();
}
function goBack(){ if(hIdx>0){ hIdx--; page=hist[hIdx]; render(); } }
function goFwd(){ if(hIdx<hist.length-1){ hIdx++; page=hist[hIdx]; render(); } }
function setTab(t){ tab=t; render(); }

function updateDot(){
  const d = document.getElementById('uartDot');
  if(!S.uart || S.err){ d.style.background='var(--red)'; }
  else if(S.usb){ d.style.background='#87F080'; }
  else { d.style.background='var(--green)'; }
}

function updateNav(){
  const nb = document.getElementById('navbar');
  if(page==='WELCOME'){ nb.style.display='none'; return; }
  nb.style.display='flex';
  document.getElementById('btnBack').className = 'nav-btn'+(hIdx>0?'':' disabled');
  document.getElementById('btnFwd').className  = 'nav-btn'+(hIdx<hist.length-1?'':' disabled');
  document.getElementById('btnGear').style.display = (page==='SET3'||page==='SET1')?'flex':'none';
  document.getElementById('btnTeam').style.display = (page==='SURPRISE')?'flex':'none';
  updateDot();

  const titles={MAIN:'Ga3fr El3omda',SCOPE:'Oscilloscope',SET3:'3-Phase Setting',SET1:'1-Phase Setting',ADV:'Adv. Settings',SURPRISE:'Surprise',TEAM:'Meet the Team',M0:'SVM',M1:'SPWM',M2:'Square 180',M3:'Square 120',M4:'1Ph SPWM',M5:'1Ph Unipolar',M6:'1Ph Square'};
  const nc = document.getElementById('navCenter');
  if(page!=='SURPRISE' && (S.ramp==='STARTING'||S.ramp==='BRAKING'||S.ramp==='REVERSING')){
    let col = S.ramp==='BRAKING'?'var(--red)':(S.rev?'var(--sky)':'var(--green)');
    let lbl = S.rev ? ('REV '+(S.dir===1?'A-B-C':'A-C-B')+' '+S.pct+'%')
                    : (S.ramp==='STARTING' ? ('START '+S.pct+'% ('+(((100-S.pct)/100)*S.sstart).toFixed(1)+'s)')
                                           : ('BRAKE '+S.pct+'% ('+((S.pct/100)*S.brake).toFixed(1)+'s)'));
    nc.innerHTML = `<div class="nav-pill"><div class="nav-pill-txt">${lbl}</div><div class="nav-bar-bg"><div class="nav-bar-fg" style="width:${S.pct}%;background:${col}"></div></div></div>`;
  } else {
    nc.innerHTML = `<div class="nav-title">${titles[page]||'Ga3fr El3omda'}</div>`;
  }
}

function drawWaveCanvas(id, idx){
  const c = document.getElementById(id); if(!c) return;
  const ctx = c.getContext('2d'), w=c.width=Math.max(240,c.clientWidth), h=c.height=Math.max(160,c.clientHeight);
  ctx.clearRect(0,0,w,h);
  const mid=h/2, amp=h/2-14;
  ctx.strokeStyle='#204D6B'; ctx.lineWidth=1;
  ctx.beginPath(); ctx.moveTo(0,mid); ctx.lineTo(w,mid);
  for(let g=1;g<6;g++){ let gx=w*g/6; ctx.moveTo(gx,8); ctx.lineTo(gx,h-8); }
  ctx.stroke();

  const cfg = idx>=4 ? S.cfg1[idx-4] : S.cfg3[idx];
  const m = cfg[0]/100, cyc = Math.max(8, Math.min(42, Math.round(8 + (cfg[1]-100)/59900*34)));
  ctx.strokeStyle='#38BDF8'; ctx.lineWidth=1.5; ctx.beginPath();
  let refPts=[];
  for(let px=0;px<w;px++){
    const rad = 2*Math.PI*px/w; let out=0, refW=null;
    if(idx===0){
      let ref=Math.max(-1,Math.min(1,m*(Math.sin(rad)+Math.sin(3*rad)/6)*1.15));
      refW=ref;
      let tri=2*Math.abs(2*((cyc*px/w)%1)-1)-1;
      out = m<0.02?0:(Math.abs(ref)>Math.abs(tri)?(ref>=0?0.85:-0.85):(ref>=0?0.35:-0.35));
    } else if(idx===1||idx===4){
      let ref=m*Math.sin(rad), tri=2*Math.abs(2*((cyc*px/w)%1)-1)-1;
      refW=ref;
      out = m<0.02?0:(ref>=tri?0.9:-0.9);
    } else if(idx===5){
      let ref=m*Math.sin(rad), tp=(cyc*px/w)%1, tri=tp<0.5?tp*2:(1-tp)*2;
      refW=ref;
      out = m<0.02?0:(ref>=0?(ref>=tri?0.9:0):(-ref>=tri?-0.9:0));
    } else if(idx===6){
      let env=Math.sin(rad)>=0?0.85:-0.85;
      if(S.chop){
        let cp=(cyc*px/w)%1;
        out = m<0.02?0:(cp<m?env:0);
      } else { out = env; }
    } else if(idx===2){
      let d=360*px/w, env=d<60?0.45:d<120?0.9:d<180?0.45:d<240?-0.45:d<300?-0.9:-0.45;
      out = S.chop ? (m<0.02?0:(((cyc*px/w)%1)<m?env:0)) : env;
    } else {
      let d=360*px/w, env=d<120?0.85:d<180?0:d<300?-0.85:0;
      out = S.chop ? ((m<0.02||env===0)?0:(((cyc*px/w)%1)<m?env:0)) : env;
    }
    let y = mid - out*amp;
    if(px===0) ctx.moveTo(px,y); else ctx.lineTo(px,y);
    if(refW!==null) refPts.push(mid - refW*amp*0.85);
  }
  ctx.stroke();
  if(refPts.length){
    ctx.strokeStyle='#00C853'; ctx.lineWidth=1.5; ctx.beginPath();
    refPts.forEach((ry,px)=>{ if(px===0) ctx.moveTo(px,ry); else ctx.lineTo(px,ry); });
    ctx.stroke();
  }
}

function draw3PhWave(id, is1ph){
  const c = document.getElementById(id); if(!c) return;
  const ctx=c.getContext('2d'), w=c.width=Math.max(240,c.clientWidth), h=c.height=Math.max(160,c.clientHeight);
  ctx.clearRect(0,0,w,h);
  const mid=h/2, amp=h/2-16;
  ctx.strokeStyle='#204D6B'; ctx.lineWidth=1;
  ctx.beginPath(); ctx.moveTo(0,mid); ctx.lineTo(w,mid);
  for(let g=1;g<6;g++){ let gx=w*g/6; ctx.moveTo(gx,8); ctx.lineTo(gx,h-8); }
  ctx.stroke();

  const cyc = 1 + (S.fout-1)/199*6;
  const shifts = is1ph ? (((S.mask1&1?1:0)+(S.mask1&2?1:0)+(S.mask1&4?1:0))>=2?[0,Math.PI]:[0])
                       : [0, S.dir===1?-2*Math.PI/3:2*Math.PI/3, S.dir===1?2*Math.PI/3:-2*Math.PI/3];
  const cols = ['#38BDF8','#00C853','#FFD400'];
  const lbls = is1ph ? ['Leg1','Leg2'] : ['A','B','C'];
  shifts.forEach((sh,i)=>{
    ctx.strokeStyle=cols[i]; ctx.lineWidth=2.2; ctx.beginPath();
    for(let px=0;px<w;px++){
      let y=mid-Math.sin(2*Math.PI*cyc*px/w + sh)*amp;
      if(px===0) ctx.moveTo(px,y); else ctx.lineTo(px,y);
    }
    ctx.stroke();
    ctx.fillStyle=cols[i]; ctx.font='bold 12px Segoe UI,Arial';
    ctx.fillText(lbls[i], 8+i*34, 16);
  });
}

function seqDiagramSvg(){
  const cw = S.dir===1;
  const col = cw ? '#00C853' : '#D00020';
  const lblB = cw ? 'B' : 'C';
  const lblC = cw ? 'C' : 'B';
  return `<svg class="seq-svg" viewBox="0 0 120 120">
    <circle cx="60" cy="60" r="38" fill="none" stroke="${col}" stroke-width="3" stroke-dasharray="6 4"/>
    ${cw
      ? '<polygon points="94,46 103,60 91,61" fill="#00C853"/>'
      : '<polygon points="26,46 17,60 29,61" fill="#D00020"/>'}
    <circle cx="60" cy="18" r="13" fill="#08182E" stroke="#38BDF8" stroke-width="2"/>
    <text x="60" y="23" text-anchor="middle" fill="#fff" font-size="13" font-weight="800">A</text>
    <circle cx="96" cy="84" r="13" fill="#08182E" stroke="#00C853" stroke-width="2"/>
    <text x="96" y="89" text-anchor="middle" fill="#fff" font-size="13" font-weight="800">${lblB}</text>
    <circle cx="24" cy="84" r="13" fill="#08182E" stroke="#FFD400" stroke-width="2"/>
    <text x="24" y="89" text-anchor="middle" fill="#fff" font-size="13" font-weight="800">${lblC}</text>
    <text x="60" y="65" text-anchor="middle" fill="${col}" font-size="13" font-weight="800">${cw?'CW':'CCW'}</text>
  </svg>`;
}

function onModInput(idx, modVal, fswVal, final){
  dragLockUntil = Date.now() + (final ? 250 : 600);
  const cfg = idx>=4 ? S.cfg1[idx-4] : S.cfg3[idx];
  cfg[0] = parseInt(modVal); cfg[1] = parseInt(fswVal);
  const lm=document.getElementById('lblMod'), lf=document.getElementById('lblFsw');
  if(lm) lm.textContent = cfg[0]+'%';
  if(lf) lf.textContent = cfg[1]>=1000?(cfg[1]/1000).toFixed(1)+' kHz':cfg[1]+' Hz';
  drawWaveCanvas('modC', idx);
  if(final) send(`CMD:CFG:${idx}:${cfg[0]}:${cfg[1]}`);
  else sendThrottled(`CMD:CFG:${idx}:${cfg[0]}:${cfg[1]}`);
}

function onOutFreqInput(val, is1ph, final){
  dragLockUntil = Date.now() + (final ? 250 : 600);
  S.fout = parseInt(val);
  const l1=document.getElementById('lblFoutH'), l2=document.getElementById('lblFoutB');
  if(l1) l1.textContent = S.fout+' Hz';
  if(l2) l2.textContent = S.fout+' Hz';
  draw3PhWave(is1ph?'w1':'w3', is1ph);
  if(final) send(`CMD:OUT:${S.fout}:${S.dir}`);
  else sendThrottled(`CMD:OUT:${S.fout}:${S.dir}`);
}

function render(){
  updateNav();
  const b = document.getElementById('body');
  if(page==='WELCOME'){
    b.innerHTML = `<div class="welcome">
      <div class="w-img"><img src="/img/ga3fr.bmp"></div>
      <div class="w-right">
        <img class="w-title" src="/img/title.bmp">
        <div class="btn-gold" onclick="navTo('SURPRISE')">Surprise</div>
        <div class="btn-join" onclick="navTo('MAIN')">JOIN</div>
      </div></div>`;
    return;
  }
  if(page==='MAIN'){
    let right='';
    if(tab==='MEAS'){
      right = `<div class="grid2x2">
        <div class="card"><div class="card-hdr">V<sub>an</sub></div><div class="meas-val" id="vVan">${S.van.toFixed(2)}</div><div class="meas-unit">Volt</div></div>
        <div class="card"><div class="card-hdr">V<sub>ab</sub></div><div class="meas-val" id="vVab">${S.vab.toFixed(2)}</div><div class="meas-unit">Volt</div></div>
        <div class="card"><div class="card-hdr">I</div><div class="meas-rows">
          <div class="meas-row"><span class="meas-lbl">I<sub>dc</sub></span><span><span class="meas-rval" id="vIdc">${S.idc.toFixed(2)}</span><span class="meas-runit">A</span></span></div>
          <div class="meas-row"><span class="meas-lbl">I<sub>ac</sub></span><span><span class="meas-rval" id="vVac">${S.vac.toFixed(2)}</span><span class="meas-runit">A</span></span></div>
        </div></div>
        <div class="card"><div class="card-hdr">P</div><div class="meas-rows">
          <div class="meas-row"><span class="meas-lbl">P<sub>in</sub></span><span><span class="meas-rval" id="vPin">${S.pin.toFixed(2)}</span><span class="meas-runit">W</span></span></div>
          <div class="meas-row"><span class="meas-lbl">P<sub>out</sub></span><span><span class="meas-rval" id="vPout">${S.pout.toFixed(2)}</span><span class="meas-runit">W</span></span></div>
        </div></div>
      </div>
      <div class="bottom-row"><div class="btn-green" onclick="navTo('SCOPE')">Oscilloscope</div></div>`;
    } else if(tab==='3PH'){
      const cards=[['SVM',1,'M0'],['SPWM',2,'M1'],['Square 180',3,'M2'],['Square 120',4,'M3']];
      right = `<div class="grid2x2">` + cards.map(c=>`<div class="card ${S.m3===c[1]?'on':''}">
        <div class="card-hdr">${c[0]}</div>
        <div class="card-ctrl"><div class="toggle ${S.m3===c[1]?'on':''}" onclick="send('CMD:MODE3:${S.m3===c[1]?0:c[1]}')">${S.m3===c[1]?'ON':'OFF'}</div>
        <div class="arrow-btn" onclick="navTo('${c[2]}')">&#10140;</div></div></div>`).join('') +
      `</div><div class="bottom-row">
        <div class="btn-green" onclick="navTo('SET3')">Open Setting</div>
        <div class="${S.run3?'btn-red':'btn-green'}" onclick="send('CMD:${S.run3?'STOP3':'START3'}')">${S.run3?'Stop System':'Start System'}</div>
      </div>`;
    } else {
      const phs = ['A','B','C'].map((n,i)=>{
        const chk=(S.mask1&(1<<i))!==0;
        return `<div class="ph-item ${chk?'chk':''}" onclick="send('CMD:PH1:${i}')"><div class="ph-box ${chk?'chk':''}">${chk?'&#10003;':''}</div><div class="ph-lbl">${n}</div></div>`;
      }).join('');
      right = `<div class="grid2x2">
        <div class="card ${S.m1===1?'on':''}"><div class="card-hdr">SPWM</div><div class="card-ctrl"><div class="toggle ${S.m1===1?'on':''}" onclick="send('CMD:MODE1:${S.m1===1?0:1}')">${S.m1===1?'ON':'OFF'}</div><div class="arrow-btn" onclick="navTo('M4')">&#10140;</div></div></div>
        <div class="card ${S.m1===2?'on':''}"><div class="card-hdr">Unipolar</div><div class="card-ctrl"><div class="toggle ${S.m1===2?'on':''}" onclick="send('CMD:MODE1:${S.m1===2?0:2}')">${S.m1===2?'ON':'OFF'}</div><div class="arrow-btn" onclick="navTo('M5')">&#10140;</div></div></div>
        <div class="card ${S.mask1?'on':''}"><div class="card-hdr">Phase</div><div class="ph-row">${phs}</div></div>
        <div class="card ${S.m1===3?'on':''}"><div class="card-hdr">Square</div><div class="card-ctrl"><div class="toggle ${S.m1===3?'on':''}" onclick="send('CMD:MODE1:${S.m1===3?0:3}')">${S.m1===3?'ON':'OFF'}</div><div class="arrow-btn" onclick="navTo('M6')">&#10140;</div></div></div>
      </div><div class="bottom-row">
        <div class="btn-green" onclick="navTo('SET1')">Open Setting</div>
        <div class="${S.run1?'btn-red':'btn-green'}" onclick="send('CMD:${S.run1?'STOP1':'START1'}')">${S.run1?'Stop System':'Start System'}</div>
      </div>`;
    }
    b.innerHTML = `<div class="sidebar">
      <div class="c-btn ${tab==='MEAS'?'active':''}" onclick="setTab('MEAS')">Measure</div>
      <div class="c-btn ${tab==='3PH'?'active':''}" onclick="setTab('3PH')">Three<br>Phase</div>
      <div class="c-btn ${tab==='1PH'?'active':''}" onclick="setTab('1PH')">Single<br>Phase</div>
    </div><div class="content">${right}</div>`;
    return;
  }
  if(page.startsWith('M')){
    const idx=parseInt(page.slice(1)); const cfg=idx>=4?S.cfg1[idx-4]:S.cfg3[idx];
    const isSq = (idx===2||idx===3||idx===6);
    const activeSliders = (!isSq) || S.chop;
    const mTxt = activeSliders ? (cfg[0]+'%') : 'PURE';
    const fTxt = !activeSliders ? 'OFF' : (cfg[1]>=1000?(cfg[1]/1000).toFixed(1)+' kHz':cfg[1]+' Hz');
    const pwmBtn = isSq ? `<span id="btnChop" class="pwm-pill ${S.chop?'on':''}" onclick="send('CMD:CHOP:${S.chop?0:1}')">PWM: ${S.chop?'ON':'OFF'}</span>` : '';
    b.innerHTML = `<div class="subpage">
      <div class="plot-box"><div class="plot-hdr"><span>Expected Phase Output (Van)</span>${pwmBtn}</div><canvas id="modC"></canvas></div>
      <div class="sliders-row">
        <div id="boxMod" class="slider-box ${activeSliders?'':'disabled'}"><div class="slider-top"><span>Mod Index</span><span id="lblMod">${mTxt}</span></div>
          <input id="rngMod" type="range" min="0" max="100" value="${cfg[0]}" ${activeSliders?'':'disabled'} ontouchstart="dragLockUntil=Date.now()+2000" onmousedown="dragLockUntil=Date.now()+2000" oninput="onModInput(${idx},this.value,document.getElementById('rngFsw').value,false)" onchange="onModInput(${idx},this.value,document.getElementById('rngFsw').value,true)"></div>
        <div id="boxFsw" class="slider-box ${activeSliders?'':'disabled'}"><div class="slider-top"><span>Sw. Freq</span><span id="lblFsw">${fTxt}</span></div>
          <input id="rngFsw" type="range" min="100" max="60000" step="100" value="${cfg[1]}" ${activeSliders?'':'disabled'} ontouchstart="dragLockUntil=Date.now()+2000" onmousedown="dragLockUntil=Date.now()+2000" oninput="onModInput(${idx},document.getElementById('rngMod').value,this.value,false)" onchange="onModInput(${idx},document.getElementById('rngMod').value,this.value,true)"></div>
      </div></div>`;
    drawWaveCanvas('modC', idx);
    return;
  }
  if(page==='SET3'){
    b.innerHTML = `<div class="subpage">
      <div class="set-top">
        <div class="plot-box"><div class="plot-hdr"><span>3-Phase Output Wave</span><span id="lblFoutH">${S.fout} Hz</span></div><canvas id="w3"></canvas>
          <div class="ramp-pill" id="lblRamp">${S.ramp} ${S.pct}%</div></div>
        <div class="card seq-card"><div class="card-hdr">Seq: ${S.dir===1?'A -> B -> C':'A -> C -> B'}</div>
          ${seqDiagramSvg()}</div>
      </div>
      <div class="set-bot">
        <div class="slider-box"><div class="slider-top"><span>Output Freq</span><span id="lblFoutB">${S.fout} Hz</span></div>
          <input id="rngFout" type="range" min="1" max="200" value="${S.fout}" ontouchstart="dragLockUntil=Date.now()+2000" onmousedown="dragLockUntil=Date.now()+2000" oninput="onOutFreqInput(this.value,false,false)" onchange="onOutFreqInput(this.value,false,true)"></div>
        <div class="${S.dir===1?'btn-green':'btn-red'}" style="flex:0.75;min-height:54px" onclick="send('CMD:OUT:${S.fout}:${S.dir===1?-1:1}')">Reverse Sequence (${S.dir===1?'A-B-C':'A-C-B'})</div>
      </div></div>`;
    draw3PhWave('w3', false);
    return;
  }
  if(page==='SET1'){
    const cnt=(S.mask1&1?1:0)+(S.mask1&2?1:0)+(S.mask1&4?1:0);
    const phs=['A','B','C'].filter((_,i)=>S.mask1&(1<<i)).join(' & ')||'None';
    const mn=['None','SPWM','Unipolar','Square'][S.m1];
    b.innerHTML = `<div class="subpage">
      <div class="set-top">
        <div class="plot-box"><div class="plot-hdr"><span>1-Ph Output</span><span id="lblFoutH">${S.fout} Hz</span></div><canvas id="w1"></canvas>
          <div class="ramp-pill" id="lblRamp">${S.ramp} ${S.pct}%</div></div>
        <div class="card seq-card"><div class="card-hdr">1-Phase Info</div>
          <div style="flex:1;display:flex;flex-direction:column;align-items:center;justify-content:space-around;gap:8px;padding:8px 0">
            <div style="font-size:14px">${cnt>=2?'2-Leg H-Bridge':(cnt===1?'1-Leg Half-Bridge':'No Phase')}</div>
            <div style="font-size:21px;font-weight:800;color:var(--green)">Phases: ${phs}</div>
            <div style="font-size:13px;color:var(--cyan)">Mode: ${mn}</div>
          </div></div>
      </div>
      <div class="set-bot">
        <div class="slider-box"><div class="slider-top"><span>Output Freq</span><span id="lblFoutB">${S.fout} Hz</span></div>
          <input id="rngFout" type="range" min="1" max="200" value="${S.fout}" ontouchstart="dragLockUntil=Date.now()+2000" onmousedown="dragLockUntil=Date.now()+2000" oninput="onOutFreqInput(this.value,true,false)" onchange="onOutFreqInput(this.value,true,true)"></div>
      </div></div>`;
    draw3PhWave('w1', true);
    return;
  }
  if(page==='ADV'){
    b.innerHTML = `<div class="grid2x2" style="width:100%">
      <div class="card"><div class="card-hdr">Starting</div><div class="step-ctrl">
        <button class="step-btn" onclick="send('CMD:ADV:${Math.max(0,S.sstart-1)}:${S.brake}:${S.vf?1:0}')">&lt;</button>
        <div style="font-size:24px;font-weight:800">${S.sstart} s</div>
        <button class="step-btn" onclick="send('CMD:ADV:${Math.min(10,S.sstart+1)}:${S.brake}:${S.vf?1:0}')">&gt;</button>
      </div></div>
      <div class="card"><div class="card-hdr">Braking</div><div class="step-ctrl">
        <button class="step-btn" onclick="send('CMD:ADV:${S.sstart}:${Math.max(0,S.brake-1)}:${S.vf?1:0}')">&lt;</button>
        <div style="font-size:24px;font-weight:800">${S.brake} s</div>
        <button class="step-btn" onclick="send('CMD:ADV:${S.sstart}:${Math.min(10,S.brake+1)}:${S.vf?1:0}')">&gt;</button>
      </div></div>
      <div class="card ${S.vf?'on':''}"><div class="card-hdr">V/f Control</div>
        <div style="flex:1;display:flex;align-items:center;justify-content:center;padding:8px 0">
          <div class="${S.vf?'btn-green':'btn-red'}" style="max-width:150px;background:${S.vf?'var(--green)':'var(--bg)'};border-color:#fff" onclick="send('CMD:ADV:${S.sstart}:${S.brake}:${S.vf?0:1}')">${S.vf?'ON':'OFF'}</div>
        </div></div>
      <div class="card"><div class="card-hdr">Reset Config</div>
        <div style="flex:1;display:flex;align-items:center;justify-content:center;padding:8px 0">
          <div class="btn-red" style="max-width:160px" onclick="send('CMD:RESET')">Default</div>
        </div></div>
    </div>`;
    return;
  }
  if(page==='SCOPE'){
    const any = S.run3||S.run1, is1 = S.run1;
    const idx = is1?(S.m1>=1?S.m1+3:4):(S.m3>=1?S.m3-1:1);
    const cfg = idx>=4?S.cfg1[idx-4]:S.cfg3[idx];
    const pureSq = any && !S.chop && ((is1&&S.m1===3)||(!is1&&(S.m3===3||S.m3===4)));
    const modeN = !any?'---':(is1?['None','SPWM','Unipol','Square'][S.m1]:['None','SVM','SPWM','SQ180','SQ120'][S.m3]);
    const topoN = !any?'---':(is1?(((S.mask1&1?1:0)+(S.mask1&2?1:0)+(S.mask1&4?1:0))>=2?'H-Brdg':'Half'):(S.dir===1?'A-B-C':'A-C-B'));
    const fswN  = !any?'0 Hz':(pureSq?'PURE':(cfg[1]>=1000?(cfg[1]/1000).toFixed(1)+'kHz':cfg[1]+'Hz'));
    const maN   = !any?'0%':(pureSq?'100%':(cfg[0]+'%'));
    b.innerHTML = `<div class="scope-wrap">
      <div class="scope-left">
        <div class="plot-hdr"><span>${any?(is1?'Expected 1-Ph Output':'Expected 3-Ph Output'):'Oscilloscope Output'}</span>
          <span style="padding:2px 10px;border-radius:5px;color:#fff;background:${any?'var(--green)':'var(--red)'}">${any?'RUN':'STOP'}</span></div>
        ${any?'<canvas id="scC"></canvas>':'<div style="flex:1;min-height:180px;display:flex;align-items:center;justify-content:center;color:var(--cyan);font-size:18px;font-weight:800;text-align:center">Start System to display</div>'}
      </div>
      <div class="scope-right">
        <div class="scope-info">
          <div class="scope-row"><span>Type</span><span>${any?(is1?'1-Ph':'3-Ph'):'---'}</span></div>
          <div class="scope-row"><span>Mode</span><span>${modeN}</span></div>
          <div class="scope-row"><span>ma</span><span>${maN}</span></div>
          <div class="scope-row"><span>Fsw</span><span>${fswN}</span></div>
          <div class="scope-row"><span>Fout</span><span>${any?S.fout+'Hz':'0 Hz'}</span></div>
          <div class="scope-row"><span>${is1&&any?'Topo':'Seq'}</span><span>${topoN}</span></div>
        </div>
        <div class="scope-ph"><div style="font-size:12px;color:var(--cyan);font-weight:700">Phases</div>
          <div style="width:100%;display:flex;justify-content:space-around">
            ${['A','B','C'].map((n,i)=>{
              const on = any && (is1?((S.mask1&(1<<i))!==0):true);
              return `<div style="display:flex;flex-direction:column;align-items:center;gap:4px"><div class="led ${on?'on':''}"></div><b>${n}</b></div>`;
            }).join('')}
          </div></div>
      </div></div>`;
    if(any) drawWaveCanvas('scC', idx);
    return;
  }
  if(page==='SURPRISE'){
    b.innerHTML = `<div class="surp-wrap">
      <div class="king-txt">Mohanad The King</div>
      <div class="photo-frame" style="max-width:380px"><img src="/img/mohanad.bmp"></div>
    </div>`;
    return;
  }
  if(page==='TEAM'){
    b.innerHTML = `<div class="surp-wrap">
      <div class="photo-frame" style="max-width:440px"><img src="/img/team.bmp"></div>
      <div class="team-strip"><div class="gold-dot"></div><span id="teamTxt">${TEAMS[teamIdx%4]}</span><div class="gold-dot"></div></div>
    </div>`;
  }
}

function updateUI(){
  updateNav();
  if(Date.now()<dragLockUntil) return;
  if(page==='MAIN'&&tab==='MEAS'){
    const e1=document.getElementById('vVan');
    if(e1){
      e1.textContent=S.van.toFixed(2);
      document.getElementById('vVab').textContent=S.vab.toFixed(2);
      document.getElementById('vIdc').textContent=S.idc.toFixed(2);
      document.getElementById('vVac').textContent=S.vac.toFixed(2);
      document.getElementById('vPin').textContent=S.pin.toFixed(2);
      document.getElementById('vPout').textContent=S.pout.toFixed(2);
      return;
    }
  }
  if(page.startsWith('M')){
    const idx=parseInt(page.slice(1)), cfg=idx>=4?S.cfg1[idx-4]:S.cfg3[idx];
    const isSq=(idx===2||idx===3||idx===6), activeSliders=(!isSq)||S.chop;
    const rm=document.getElementById('rngMod'), rf=document.getElementById('rngFsw');
    if(rm && rf){
      const bc=document.getElementById('btnChop');
      if(bc){ bc.className='pwm-pill'+(S.chop?' on':''); bc.textContent='PWM: '+(S.chop?'ON':'OFF'); bc.setAttribute('onclick', `send('CMD:CHOP:${S.chop?0:1}')`); }
      const bm=document.getElementById('boxMod'), bf=document.getElementById('boxFsw');
      if(bm) bm.className='slider-box'+(activeSliders?'':' disabled');
      if(bf) bf.className='slider-box'+(activeSliders?'':' disabled');
      rm.disabled=!activeSliders; rf.disabled=!activeSliders;
      rm.value=cfg[0];
      rf.value=cfg[1];
      document.getElementById('lblMod').textContent=activeSliders?(cfg[0]+'%'):'PURE';
      document.getElementById('lblFsw').textContent=!activeSliders?'OFF':(cfg[1]>=1000?(cfg[1]/1000).toFixed(1)+' kHz':cfg[1]+' Hz');
      drawWaveCanvas('modC', idx);
      return;
    }
  }
  if(page==='SET3'||page==='SET1'){
    const rf=document.getElementById('rngFout');
    if(rf){
      const lr=document.getElementById('lblRamp');
      if(lr) lr.textContent=S.ramp+' '+S.pct+'%';
      if(rf.value!=S.fout){
        rf.value=S.fout;
        document.getElementById('lblFoutH').textContent=S.fout+' Hz';
        document.getElementById('lblFoutB').textContent=S.fout+' Hz';
        draw3PhWave(page==='SET1'?'w1':'w3', page==='SET1');
      }
      if(page==='SET3'){
        const seqTitle=document.querySelector('.seq-card .card-hdr');
        const expected='Seq: '+(S.dir===1?'A -> B -> C':'A -> C -> B');
        if(seqTitle && seqTitle.textContent!==expected){ render(); return; }
      }
      return;
    }
  }
  render();
}

window.addEventListener('resize', ()=>{
  if(page.startsWith('M')) drawWaveCanvas('modC', parseInt(page.slice(1)));
  else if(page==='SET3') draw3PhWave('w3', false);
  else if(page==='SET1') draw3PhWave('w1', true);
  else if(page==='SCOPE' && (S.run3||S.run1)){
    const is1=S.run1, idx=is1?(S.m1>=1?S.m1+3:4):(S.m3>=1?S.m3-1:1);
    drawWaveCanvas('scC', idx);
  }
});
setInterval(()=>{ if(page==='TEAM'){ teamIdx=(teamIdx+1)%4; const el=document.getElementById('teamTxt'); if(el) el.textContent=TEAMS[teamIdx]; } }, 3000);
render();
</script>
</body>
</html>
)rawliteral";
