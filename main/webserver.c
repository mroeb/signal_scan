#include "webserver.h"
#include "scanner.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static const char *TAG = "webserver";

static const char HTML[] =
"<!DOCTYPE html><html><head>"
"<meta name='viewport' content='width=device-width,initial-scale=1'>"
"<title>ESP32 Signal Scanner</title>"
"<style>"
"*{box-sizing:border-box;margin:0;padding:0}"
"body{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',sans-serif;"
"background:#0a0a0f;color:#e0e0e0;padding:16px;max-width:600px;margin:0 auto}"
"h1{color:#7eb8f7;margin-bottom:2px;font-size:1.3em;letter-spacing:.5px}"
"p.sub{color:#555;font-size:.8em;margin-bottom:14px}"
".card{background:#111118;border:1px solid #1e1e2e;border-radius:14px;"
"padding:16px;margin-bottom:14px;box-shadow:0 4px 24px rgba(0,0,0,.4)}"
"h2{font-size:.85em;color:#7eb8f7;margin-bottom:12px;text-transform:uppercase;"
"letter-spacing:1px;opacity:.8}"
".best{background:linear-gradient(135deg,#0d1f0d,#111a11);"
"border:1px solid #2d5a2d;border-radius:14px;padding:14px;margin-bottom:14px}"
".best-ch{font-size:2.5em;font-weight:700;color:#4caf50;line-height:1}"
".best-label{font-size:.75em;color:#888;margin-top:2px}"
".best-row{display:flex;align-items:center;gap:16px}"
".best-info{flex:1}"
".best-info b{color:#e0e0e0;font-size:.95em}"
".best-info small{color:#666;font-size:.75em;display:block;margin-top:2px}"
"/* countdown ring */"
".ring{position:relative;width:52px;height:52px;flex-shrink:0}"
".ring svg{transform:rotate(-90deg)}"
".ring-label{position:absolute;inset:0;display:flex;align-items:center;"
"justify-content:center;font-size:.75em;color:#4caf50;font-weight:600}"
"/* channel chart */"
".ch-grid{display:grid;grid-template-columns:repeat(13,1fr);gap:3px;align-items:end;height:100px}"
".ch-bar-wrap{display:flex;flex-direction:column;align-items:center;gap:3px}"
".ch-bar{width:100%;border-radius:3px 3px 0 0;transition:height .6s cubic-bezier(.34,1.56,.64,1),"
"background .4s;min-height:4px;position:relative}"
".ch-bar.best-bar{box-shadow:0 0 8px rgba(76,175,80,.5)}"
".ch-num{font-size:.6em;color:#555;text-align:center}"
".ch-count{font-size:.55em;font-weight:600;text-align:center;min-height:10px;"
"transition:color .3s}"
"/* network list */"
".net-item{margin-bottom:10px}"
".net-header{display:flex;justify-content:space-between;align-items:baseline;margin-bottom:3px}"
".net-name{font-size:.82em;color:#ccc;max-width:60%;overflow:hidden;text-overflow:ellipsis;"
"white-space:nowrap}"
".net-meta{font-size:.72em;color:#555;text-align:right}"
".net-rssi{font-weight:600}"
".bar-bg{background:#1a1a2a;border-radius:3px;height:6px;overflow:hidden}"
".bar-fg{height:6px;border-radius:3px;transition:width .6s cubic-bezier(.34,1.56,.64,1)}"
".tag{display:inline-block;font-size:.6em;padding:1px 5px;border-radius:6px;"
"background:#1e1e2e;color:#666;margin-left:4px;vertical-align:middle}"
".tag.open{background:#1a2e1a;color:#4caf50}"
"/* sparkline */"
".spark{margin-top:4px}"
"/* scan status */"
".status-bar{display:flex;justify-content:space-between;align-items:center;"
"font-size:.72em;color:#444;margin-top:2px}"
".scanning-dot{width:6px;height:6px;border-radius:50%;background:#4caf50;"
"display:inline-block;margin-right:5px;animation:pulse 1s infinite}"
"@keyframes pulse{0%,100%{opacity:1;transform:scale(1)}"
"50%{opacity:.4;transform:scale(.7)}}"
".hidden{display:none}"
"</style></head><body>"

"<h1>Signal Scanner</h1>"
"<p class='sub'>ESP32 &mdash; 2.4 GHz WiFi Monitor</p>"

"<!-- Best channel card -->"
"<div class='best'>"
"<h2>Router Recommendation</h2>"
"<div class='best-row'>"
"<div><div class='best-ch' id='bestCh'>-</div>"
"<div class='best-label'>Best Channel</div></div>"
"<div class='best-info'><b id='bestDesc'>Scanning...</b>"
"<small id='bestSub'></small></div>"
"<div class='ring'>"
"<svg width='52' height='52' viewBox='0 0 52 52'>"
"<circle cx='26' cy='26' r='22' fill='none' stroke='#1e1e2e' stroke-width='4'/>"
"<circle id='ringArc' cx='26' cy='26' r='22' fill='none' stroke='#4caf50'"
" stroke-width='4' stroke-dasharray='138' stroke-dashoffset='138'"
" stroke-linecap='round' style='transition:stroke-dashoffset .5s'/>"
"</svg>"
"<div class='ring-label' id='ringNum'>10</div>"
"</div></div></div>"

"<!-- Channel chart -->"
"<div class='card'>"
"<h2>Channel Congestion</h2>"
"<div class='ch-grid' id='chGrid'></div>"
"<div style='display:flex;justify-content:space-between;margin-top:6px'>"
"<span style='font-size:.65em;color:#333'>CH 1</span>"
"<span style='font-size:.65em;color:#444'>&#9646; = 1 network</span>"
"<span style='font-size:.65em;color:#333'>CH 13</span>"
"</div></div>"

"<div class='card'>"
"<h2>&#x1F4BE; Stored History <button onclick=\"if(confirm('Clear all stored data?')){localStorage.removeItem('esp32_scan_db');location.reload();}\" "
"style='float:right;font-size:.7em;background:#1e1e2e;border:1px solid #333;color:#888;"
"padding:2px 8px;border-radius:6px;cursor:pointer'>Clear</button></h2>"
"<div id='maStats' style='font-size:.75em;margin-bottom:8px;color:#555'>Loading history...</div>"
"<canvas id='histChart' style='width:100%;height:80px'></canvas>"
"<div style='display:flex;justify-content:space-between;margin-top:4px'>"
"<span style='font-size:.65em;color:#333'>oldest</span>"
"<span style='font-size:.65em;color:#4caf50'>&#9646; moving avg (10)</span>"
"<span style='font-size:.65em;color:#333'>newest</span>"
"</div></div>"

"<!-- Network list -->"
"<div class='card'>"
"<h2>Nearby Networks <span id='netCount' style='color:#555;font-weight:400'></span></h2>"
"<div id='netList'><div style='color:#444;font-size:.85em'>Scanning...</div></div></div>"

"<!-- Status -->"
"<div class='status-bar'>"
"<span id='scanStatus'><span class='scanning-dot'></span>Initializing...</span>"
"<span id='lastScan'></span>"
"</div>"

"<script>"
// JS
"const INTERVAL=10;"
"const RSSI_MIN=-100,RSSI_MAX=-30;"
"const history={};"
"let countdown=INTERVAL,scanning=false;"

// --- localStorage helpers ---
"const DB_KEY='esp32_scan_db';"
"const MAX_RECORDS=200;"

"function dbLoad(){"
"  try{return JSON.parse(localStorage.getItem(DB_KEY))||[];}catch{return[];}"
"}"
"function dbSave(records){"
"  try{localStorage.setItem(DB_KEY,JSON.stringify(records));}catch(e){}"
"}"
"function dbAppend(data){"
"  const records=dbLoad();"
"  records.push({"
"    ts:Date.now(),"
"    best_channel:data.best_channel,"
"    network_count:data.networks.length,"
"    avg_rssi:data.networks.length?"
"      Math.round(data.networks.reduce((s,n)=>s+n.rssi,0)/data.networks.length):0"
"  });"
"  if(records.length>MAX_RECORDS)records.splice(0,records.length-MAX_RECORDS);"
"  dbSave(records);"
"  return records;"
"}"

// Moving average over last N records
"function movingAvg(records,field,n){"
"  const slice=records.slice(-n);"
"  if(!slice.length)return null;"
"  return(slice.reduce((s,r)=>s+r[field],0)/slice.length).toFixed(1);"
"}"

// --- Chart / UI helpers (same as before) ---
"(function buildGrid(){"
"  const g=document.getElementById('chGrid');"
"  for(let ch=1;ch<=13;ch++){"
"    g.innerHTML+=`<div class='ch-bar-wrap' id='chw${ch}'>`"
"      +`<div class='ch-count' id='chc${ch}'></div>`"
"      +`<div class='ch-bar' id='chb${ch}' style='height:4px;background:#1e1e2e'></div>`"
"      +`<div class='ch-num'>${ch}</div>`"
"    +'</div>';"
"  }"
"}());"

"function rssiPct(r){return Math.max(0,Math.min(100,((r-RSSI_MIN)/(RSSI_MAX-RSSI_MIN))*100));}"
"function rssiColor(r){if(r>=-60)return'#4caf50';if(r>=-75)return'#ffb300';return'#f44336';}"

"function drawSpark(canvas,data){"
"  const W=canvas.width,H=canvas.height,ctx=canvas.getContext('2d');"
"  ctx.clearRect(0,0,W,H);"
"  if(data.length<2)return;"
"  const mn=Math.min(...data),mx=Math.max(...data),range=mx-mn||1;"
"  ctx.beginPath();ctx.strokeStyle='#3a5a8a';ctx.lineWidth=1.5;"
"  data.forEach((v,i)=>{"
"    const x=(i/(data.length-1))*W,y=H-((v-mn)/range)*(H-2)-1;"
"    i===0?ctx.moveTo(x,y):ctx.lineTo(x,y);"
"  });ctx.stroke();"
"  const lx=W,ly=H-((data[data.length-1]-mn)/range)*(H-2)-1;"
"  ctx.beginPath();ctx.arc(lx-1,ly,2.5,0,Math.PI*2);"
"  ctx.fillStyle=rssiColor(data[data.length-1]);ctx.fill();"
"}"

"function drawHistoryChart(records){"
"  const c=document.getElementById('histChart');"
"  if(!c||records.length<2)return;"
"  const W=c.offsetWidth||300,H=80;c.width=W;c.height=H;"
"  const ctx=c.getContext('2d');"
"  ctx.clearRect(0,0,W,H);"
"  const counts=records.map(r=>r.network_count);"
"  const mn=0,mx=Math.max(...counts,1);"
"  ctx.strokeStyle='#2a4a6a';ctx.lineWidth=1;"
"  ctx.beginPath();"
"  records.forEach((r,i)=>{"
"    const x=(i/(records.length-1))*W;"
"    const y=H-((r.network_count-mn)/(mx-mn))*(H-4)-2;"
"    i===0?ctx.moveTo(x,y):ctx.lineTo(x,y);"
"  });ctx.stroke();"
"  ctx.strokeStyle='#4caf50';ctx.lineWidth=1.5;"
"  const N=10;"
"  ctx.beginPath();"
"  records.forEach((r,i)=>{"
"    const slice=records.slice(Math.max(0,i-N+1),i+1);"
"    const avg=slice.reduce((s,x)=>s+x.network_count,0)/slice.length;"
"    const x=(i/(records.length-1))*W;"
"    const y=H-((avg-mn)/(mx-mn))*(H-4)-2;"
"    i===0?ctx.moveTo(x,y):ctx.lineTo(x,y);"
"  });ctx.stroke();"
"}"

"function updateCountdown(){"
"  const arc=document.getElementById('ringArc');"
"  const pct=countdown/INTERVAL;"
"  arc.style.strokeDashoffset=138-(138*pct);"
"  document.getElementById('ringNum').textContent=countdown;"
"}"

"function render(data){"
"  const records=dbAppend(data);"
"  const bc=data.best_channel;"
"  document.getElementById('bestCh').textContent='CH '+bc;"
"  const cong=[1,6,11].map(c=>{let s=0;data.networks.forEach(n=>{if(Math.abs(n.channel-c)<=2)s++;});return{c,s};});"
"  const mine=cong.find(x=>x.c===bc);"
"  document.getElementById('bestDesc').textContent="
"    mine&&mine.s===0?'No congestion on this channel'"
"    :mine?`${mine.s} network${mine.s>1?'s':''} nearby - least congested option`:'Least congested';"
"  document.getElementById('bestSub').textContent='Non-overlapping channels: 1 / 6 / 11';"
"  const ma10=movingAvg(records,'network_count',10);"
"  const ma30=movingAvg(records,'network_count',30);"
"  document.getElementById('maStats').innerHTML="
"    `<span style='color:#4caf50'>MA-10: ${ma10!==null?ma10:'-'} nets</span>`"
"    +`&nbsp;&nbsp;<span style='color:#7eb8f7'>MA-30: ${ma30!==null?ma30:'-'} nets</span>`"
"    +`&nbsp;&nbsp;<span style='color:#555'>${records.length} records stored</span>`;"
"  drawHistoryChart(records);"
"  const counts=new Array(14).fill(0);"
"  data.networks.forEach(n=>{if(n.channel>=1&&n.channel<=13)counts[n.channel]++;});"
"  const maxC=Math.max(1,...counts);"
"  for(let ch=1;ch<=13;ch++){"
"    const bar=document.getElementById('chb'+ch);"
"    const cnt=document.getElementById('chc'+ch);"
"    const isBest=ch===bc,isNonOverlap=[1,6,11].includes(ch);"
"    const pct=counts[ch]/maxC,h=Math.max(4,Math.round(pct*80));"
"    bar.style.height=h+'px';"
"    bar.style.background=isBest?'#4caf50':isNonOverlap?'#2a4a6a':'#1e1e2e';"
"    bar.className='ch-bar'+(isBest?' best-bar':'');"
"    cnt.textContent=counts[ch]>0?counts[ch]:'';"
"    cnt.style.color=isBest?'#4caf50':'#666';"
"  }"
"  document.getElementById('netCount').textContent='('+data.networks.length+')';"
"  const sorted=data.networks.sort((a,b)=>b.rssi-a.rssi);"
"  let html='';"
"  sorted.forEach(n=>{"
"    const key=n.ssid||'__hidden__';"
"    if(!history[key])history[key]=[];"
"    history[key].push(n.rssi);"
"    if(history[key].length>20)history[key].shift();"
"    const pct=rssiPct(n.rssi),col=rssiColor(n.rssi);"
"    const auth=n.authmode===0?\"<span class='tag open'>open</span>\":\"<span class='tag'>&#x1F512;</span>\";"
"    const sparkId='sp_'+key.replace(/[^a-zA-Z0-9]/g,'_');"
"    html+='<div class=\"net-item\">'"
"      +'<div class=\"net-header\">'"
"      +'<div class=\"net-name\">'+(n.ssid||'(hidden)')+auth+'</div>'"
"      +'<div class=\"net-meta\"><span class=\"net-rssi\" style=\"color:'+col+'\">'+n.rssi+' dBm</span>'"
"      +' &nbsp;CH'+n.channel+'</div></div>'"
"      +'<div class=\"bar-bg\"><div class=\"bar-fg\" style=\"width:'+pct+'%;background:'+col+'\"></div></div>'"
"      +'<div class=\"spark\"><canvas id=\"'+sparkId+'\" width=\"200\" height=\"18\"></canvas></div>'"
"      +'</div>';"
"  });"
"  document.getElementById('netList').innerHTML=html;"
"  setTimeout(()=>{"
"    sorted.forEach(n=>{"
"      const key=n.ssid||'__hidden__';"
"      const sparkId='sp_'+key.replace(/[^a-zA-Z0-9]/g,'_');"
"      const c=document.getElementById(sparkId);"
"      if(c&&history[key])drawSpark(c,history[key]);"
"    });"
"  },50);"
"  document.getElementById('lastScan').textContent='Last scan: '+new Date().toLocaleTimeString();"
"}"

"async function doScan(){"
"  if(scanning)return;"
"  scanning=true;"
"  document.getElementById('scanStatus').innerHTML=\"<span class='scanning-dot'></span>Scanning...\";"
"  try{"
"    const r=await fetch('/scan');const d=await r.json();render(d);"
"    document.getElementById('scanStatus').innerHTML=\"<span class='scanning-dot'></span>Live\";"
"  }catch(e){"
"    document.getElementById('scanStatus').textContent='Error: '+e;"
"  }"
"  scanning=false;"
"  countdown=INTERVAL;"
"}"

"function tick(){"
"  countdown--;"
"  if(countdown<=0){doScan();countdown=INTERVAL;}"
"  updateCountdown();"
"}"

"doScan();"
"setInterval(tick,1000);"
"</script></body></html>";

static esp_err_t handle_root(httpd_req_t *req) {
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, HTML, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

static esp_err_t handle_scan(httpd_req_t *req) {
    scan_result_t result = scanner_run();

    char *buf = malloc(4096);
    if (!buf) { httpd_resp_send_500(req); return ESP_FAIL; }

    int pos = 0;
    pos += snprintf(buf + pos, 4096 - pos,
        "{\"best_channel\":%d,\"networks\":[", result.best_channel);

    for (int i = 0; i < result.count; i++) {
        char safe_ssid[40] = {0};
        int si = 0;
        for (int j = 0; result.networks[i].ssid[j] && si < 38; j++) {
            char c = result.networks[i].ssid[j];
            if (c == '"' || c == '\\') safe_ssid[si++] = '\\';
            safe_ssid[si++] = c;
        }
        pos += snprintf(buf + pos, 4096 - pos,
            "%s{\"ssid\":\"%s\",\"rssi\":%d,\"channel\":%d,\"authmode\":%d}",
            i > 0 ? "," : "",
            safe_ssid,
            result.networks[i].rssi,
            result.networks[i].channel,
            result.networks[i].authmode);
    }

    pos += snprintf(buf + pos, 4096 - pos, "]}");
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, buf, pos);
    free(buf);
    return ESP_OK;
}

void webserver_start(void) {
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = 8192;
    httpd_handle_t server = NULL;

    if (httpd_start(&server, &config) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start server");
        return;
    }

    httpd_uri_t root_uri = { .uri="/",     .method=HTTP_GET, .handler=handle_root };
    httpd_uri_t scan_uri = { .uri="/scan", .method=HTTP_GET, .handler=handle_scan };
    httpd_register_uri_handler(server, &root_uri);
    httpd_register_uri_handler(server, &scan_uri);

    ESP_LOGI(TAG, "Webserver up at http://192.168.4.1");
}