// webapp.cpp – eigenes WLAN (Access Point) und eine Bedienseite, ohne Zusatz-Bibliothek.
// Die Seite fragt alle 250 ms den Stand ab (/s). Das ist zugleich das Lebenszeichen für den App-Timeout.
#include "webapp.h"
#include "config.h"
#include <WiFi.h>
#include <WebServer.h>

static WebServer server(80);
static AppCmdFn cmdFn = nullptr;
static AppStatusFn statusFn = nullptr;
static volatile uint32_t lastSeen = 0;

uint32_t appLastSeenMs() { return lastSeen; }

// Sammelt die Antwort eines Befehls in einem String
class StrOut : public Print {
 public:
  String s;
  size_t write(uint8_t c) override { s += (char)c; return 1; }
};

static const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="de"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>PPHB Funktionsmuster</title><link rel="icon" href="data:,">
<style>
:root{--ink:#14213d;--mut:#5b6779;--line:#d3dae4;--bg:#f6f5f0;--card:#fff;--blue:#1d5daa;--red:#c62828;--ok:#2e7d32;--warn:#e8752b}
*{box-sizing:border-box}body{margin:0;font-family:system-ui,Arial,sans-serif;background:var(--bg);color:var(--ink);padding:12px 12px 110px}
h1{font-size:20px;margin:4px 0 2px}h2{font-size:16px;margin:0 0 8px}
.sub{color:var(--mut);font-size:13px;margin-bottom:10px}
.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:12px;margin-bottom:12px}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(140px,1fr));gap:8px}
.t{border:1px solid var(--line);border-radius:10px;padding:8px}.t b{display:block;font-size:22px}.t span{color:var(--mut);font-size:12px}
.row{display:flex;flex-wrap:wrap;gap:8px;align-items:center;margin:6px 0}
input[type=number],input[type=text]{width:90px;padding:8px;border:1px solid var(--line);border-radius:8px;font-size:16px}
input[type=text]{flex:1;min-width:140px}
button{padding:10px 14px;border:0;border-radius:8px;background:var(--blue);color:#fff;font-size:15px}
button.sec{background:#e7ecf3;color:var(--ink)}button:disabled{opacity:.35}
#stop{position:fixed;left:12px;right:12px;bottom:12px;height:76px;font-size:28px;font-weight:700;background:var(--red);border-radius:14px}
#mode{font-weight:700}.fault{color:var(--red)}.okc{color:var(--ok)}
#conn{display:inline-block;width:12px;height:12px;border-radius:6px;background:var(--red);margin-right:6px;vertical-align:middle}
#log{white-space:pre-wrap;font-family:ui-monospace,Consolas,monospace;font-size:12px;max-height:180px;overflow:auto;background:#f2f4f7;border-radius:8px;padding:8px}
label{font-size:14px}.warn{background:#fcefe4;border-color:var(--warn)}
input[type=range]{width:100%}
</style></head><body>
<h1>PPHB Funktionsmuster</h1>
<div class="sub"><span id="conn"></span><span id="ctext">keine Verbindung</span> · Not-Aus bleibt die erste Stufe · Taste Esc = STOPP</div>

<div class="card">
<div class="row"><span>Modus: <span id="mode">–</span></span> <span id="fault" class="fault"></span></div>
<div class="grid">
<div class="t"><span>Drehzahl vorne</span><b id="r0">–</b></div>
<div class="t"><span>Drehzahl hinten</span><b id="r1">–</b></div>
<div class="t"><span>Gimbal vorne</span><b id="d0">–</b></div>
<div class="t"><span>Gimbal hinten</span><b id="d1">–</b></div>
<div class="t"><span>Kraft Wägezelle</span><b id="f">–</b></div>
<div class="t"><span>Neigung Wippe</span><b id="roll">–</b></div>
<div class="t"><span>Akku</span><b id="u">–</b></div>
<div class="t"><span>Hall-Impulse vorne / hinten</span><b id="hall" style="font-size:18px">–</b></div>
<div class="t"><span>Module · Steuerung</span><b id="mod" style="font-size:16px">–</b></div>
</div></div>

<div class="card warn">
<label><input type="checkbox" id="frei"> <b>Freigabe erfüllt:</b> Schutz zu und verschraubt, Not-Aus geprüft und in Reichweite, niemand in der Ebene der Scheiben, alle mit Schutzbrille.</label>
</div>

<div class="card"><h2>Rotoren</h2>
<div class="row"><span>Module:</span>
<button class="sec" onclick="cmd('mod 1')">vorne</button><button class="sec" onclick="cmd('mod 2')">hinten</button><button class="sec" onclick="cmd('mod 12')">beide</button></div>
<div class="row"><span>Gas µs</span><input type="number" id="thr" value="1150" min="1000" max="1400" step="10">
<button class="go" onclick="cmd('thr '+v('thr'))">Gas setzen</button></div>
<div class="row"><span>U/min</span><input type="number" id="rpm" value="1000" min="0" step="100">
<button class="go" onclick="cmd('rpm '+v('rpm'))">Drehzahl setzen</button>
<span class="sub" id="lim"></span></div>
</div>

<div class="card"><h2>Gimbal</h2>
<div class="row"><input type="range" id="dr" min="-55" max="55" step="1" value="0" oninput="$('dv').textContent=this.value+'°'"></div>
<div class="row"><b id="dv">0°</b><button class="go" onclick="cmd('d '+v('dr'))">Winkel senden</button>
<button class="sec go" onclick="setd(0)">0°</button><button class="sec go" onclick="setd(5)">+5°</button><button class="sec go" onclick="setd(-5)">−5°</button><button class="sec go" onclick="setd(10)">+10°</button><button class="sec go" onclick="setd(-10)">−10°</button></div>
</div>

<div class="card"><h2>Tests</h2>
<div class="row"><span>Sprung</span><input type="number" id="sa" value="10"> ° für <input type="number" id="st" value="1"> s <button class="go" onclick="cmd('step '+v('sa')+' '+v('st'))">Start</button></div>
<div class="row"><span>Rampe</span>±<input type="number" id="ra" value="20"> ° in <input type="number" id="rt" value="1"> s <button class="go" onclick="cmd('ramp '+v('ra')+' '+v('rt'))">Start</button></div>
<div class="row"><span>Sinus</span><input type="number" id="na" value="10"> ° <input type="number" id="nf" value="1" step="0.1"> Hz <input type="number" id="nn" value="5"> mal <button class="go" onclick="cmd('sine '+v('na')+' '+v('nf')+' '+v('nn'))">Start</button></div>
</div>

<div class="card"><h2>Kalibrieren (nur im Stillstand)</h2>
<div class="row"><button class="sec" onclick="cmd('zero')">Gimbal-Nullpunkt</button><button class="sec" onclick="cmd('tare')">Wägezelle auf 0</button>
<input type="number" id="cn" value="6.54" step="0.01"> N <button class="sec" onclick="cmd('cal '+v('cn'))">Kraft kalibrieren</button></div>
</div>

<div class="card"><h2>Befehl</h2>
<div class="row"><input type="text" id="free" placeholder="z. B. ?  oder  log 0"><button onclick="cmd($('free').value)">Senden</button></div>
<div id="log"></div></div>

<button id="stop" onclick="cmd('x')">STOPP</button>
<script>
const $=id=>document.getElementById(id);
const v=id=>$(id).value;
let fails=0;
function setd(x){$('dr').value=x;$('dv').textContent=x+'°';cmd('d '+x);}
function log(t){const l=$('log');l.textContent=t+'\n'+l.textContent.slice(0,3000);}
function gate(){const on=$('frei').checked;document.querySelectorAll('.go').forEach(b=>b.disabled=!on);}
$('frei').addEventListener('change',gate);gate();
document.addEventListener('keydown',e=>{if(e.key==='Escape'){e.preventDefault();cmd('x');}});
async function cmd(q){q=(q||'').trim();if(!q)return;
 try{const r=await fetch('/c?q='+encodeURIComponent(q),{cache:'no-store'});log('> '+q+'\n'+(await r.text()).trim());}
 catch(e){log('> '+q+'  (keine Verbindung)');}}
function f(x,d){return (x===undefined||x===null)?'–':Number(x).toFixed(d);}
function show(j){
 $('mode').textContent=j.mode;$('mode').className=j.mode=='Fehler'?'fault':(j.mode=='Stillstand'?'':'okc');
 $('fault').textContent=j.fault?('Grund: '+j.fault+' – zum Quittieren STOPP drücken'):'';
 $('r0').textContent=f(j.rpm[0],0);$('r1').textContent=f(j.rpm[1],0);
 $('d0').textContent=j.dOk[0]?f(j.d[0],1)+'°':'fehlt';$('d1').textContent=j.dOk[1]?f(j.d[1],1)+'°':'fehlt';
 $('f').textContent=f(j.F,2)+' N';$('roll').textContent=j.imu?f(j.roll,1)+'°':'fehlt';
 $('hall').textContent=j.useHall?(j.hall[0]+' / '+j.hall[1]):'aus';
 if(j.mode=='Fehler'&&$('frei').checked){$('frei').checked=false;gate();}
 $('u').textContent=j.ubat>6?f(j.ubat,2)+' V':'nur USB';
 $('mod').textContent=j.mod+' · '+(j.app?'App':'USB/keine');
 $('lim').textContent='Grenze '+f(j.rpmLimit,0)+' U/min, Gas höchstens '+f(j.thrMax,0)+' µs';}
async function poll(){
 const ac=new AbortController();const to=setTimeout(()=>ac.abort(),1000);
 try{const r=await fetch('/s',{cache:'no-store',signal:ac.signal});show(await r.json());fails=0;
  $('conn').style.background='#2e7d32';$('ctext').textContent='verbunden';}
 catch(e){if(++fails>2){$('conn').style.background='#c62828';$('ctext').textContent='keine Verbindung – Rotor stoppt nach 1,5 s';}}
 clearTimeout(to);setTimeout(poll,250);}
poll();
</script></body></html>)HTML";

static void onPage() {
  lastSeen = millis();
  server.send_P(200, "text/html; charset=utf-8", PAGE);
}

static void onStatus() {
  lastSeen = millis();
  String json;
  statusFn(json);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

static void onCommand() {
  lastSeen = millis();
  StrOut out;
  const String q = server.arg("q");
  if (q.length() > 60) { server.send(400, "text/plain; charset=utf-8", "# Befehl zu lang"); return; }
  cmdFn(q, out);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/plain; charset=utf-8", out.s.isEmpty() ? String("# ok") : out.s);
}

void appBegin(AppCmdFn cmd, AppStatusFn status) {
  cmdFn = cmd;
  statusFn = status;
  WiFi.mode(WIFI_AP);
  WiFi.softAP(WIFI_SSID, WIFI_PASS);         // eigenes Netz, kein Internet nötig; Adresse 192.168.4.1
  server.on("/", HTTP_GET, onPage);
  server.on("/s", HTTP_GET, onStatus);
  server.on("/c", HTTP_GET, onCommand);
  server.onNotFound([]() { server.send(404, "text/plain", "nicht gefunden"); });
  server.begin();
}

void appLoop() { server.handleClient(); }
