#include "webserver.h"
#include "scanner.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "webserver";

static const char HTML[] =
"<!DOCTYPE html><html><head>"
"<meta name='viewport' content='width=device-width,initial-scale=1'>"
"<title>ESP32 Signal Scanner</title>"
"<style>"
"*{box-sizing:border-box;margin:0;padding:0}"
"body{font-family:sans-serif;background:#0f0f1a;color:#e0e0e0;padding:16px}"
"h1{color:#7eb8f7;margin-bottom:4px;font-size:1.4em}"
"p.sub{color:#888;font-size:.85em;margin-bottom:16px}"
".card{background:#1a1a2e;border-radius:12px;padding:16px;margin-bottom:16px}"
"h2{font-size:1em;color:#a0c4ff;margin-bottom:10px}"
".best{background:#162a16;border:1px solid #4caf50;border-radius:10px;"
"padding:12px;margin-bottom:16px;font-size:.95em}"
".best span{color:#4caf50;font-weight:bold;font-size:1.3em}"
".bar-wrap{margin:5px 0}"
".bar-label{display:flex;justify-content:space-between;font-size:.75em;color:#aaa}"
".bar-bg{background:#2a2a3e;border-radius:4px;height:14px;width:100%;margin-top:2px}"
".bar{height:14px;border-radius:4px;transition:width .4s}"
".tag{display:inline-block;font-size:.7em;padding:1px 6px;border-radius:8px;"
"background:#2a2a4e;color:#aaa;margin-left:4px}"
".open{background:#2a3a2a;color:#8bc48b}"
"#status{font-size:.75em;color:#555;text-align:right;margin-top:8px}"
"canvas{width:100%!important;max-height:200px}"
"</style></head><body>"
"<h1>&#x1F4F6; ESP32 Signal Scanner</h1>"
"<p class='sub'>Auto-refreshes every 10s</p>"
"<div class='best' id='best'>Loading...</div>"
"<div class='card'><h2>&#x1F4CA; Channel Usage (2.4 GHz)</h2><canvas id='chChart'></canvas></div>"
"<div class='card'><h2>&#x1F4F6; Nearby Networks</h2><div id='netlist'>Scanning...</div></div>"
"<div id='status'></div>"
"<script>"
"const RSSI_MIN=-100,RSSI_MAX=-30;"
"function rssiPct(r){return Math.max(0,Math.min(100,((r-RSSI_MIN)/(RSSI_MAX-RSSI_MIN))*100));}"
"function rssiColor(r){if(r>=-60)return'#4caf50';if(r>=-75)return'#ffb300';return'#f44336';}"
"function authLabel(a){return a==0?\"<span class='tag open'>open</span>\":\"<span class='tag'>secured</span>\";}"
"function drawChart(data){"
"  const c=document.getElementById('chChart'),ctx=c.getContext('2d');"
"  c.height=180;const W=c.offsetWidth||320,H=180;c.width=W;"
"  ctx.clearRect(0,0,W,H);"
"  const counts=new Array(14).fill(0),best=data.best_channel;"
"  data.networks.forEach(n=>{if(n.channel>=1&&n.channel<=13)counts[n.channel]++;});"
"  const barW=Math.floor(W/13)-2;"
"  for(let ch=1;ch<=13;ch++){"
"    const x=(ch-1)*(barW+2)+1,cnt=counts[ch],pct=cnt/Math.max(1,...counts);"
"    const h=Math.round(pct*(H-30))+4;"
"    ctx.fillStyle=ch===best?'#4caf50':'#3a5a8a';"
"    ctx.beginPath();ctx.roundRect(x,H-h-20,barW,h,3);ctx.fill();"
"    ctx.fillStyle=ch===best?'#4caf50':'#aaa';"
"    ctx.font='11px sans-serif';ctx.textAlign='center';"
"    ctx.fillText(ch,x+barW/2,H-4);"
"    if(cnt>0){ctx.fillStyle='#fff';ctx.fillText(cnt,x+barW/2,H-h-24);}"
"  }"
"}"
"function render(data){"
"  document.getElementById('best').innerHTML="
"    '<b>&#x2705; Best channel for your router: <span>CH '+data.best_channel+'</span></b><br>'"
"    +'<small style=\"color:#aaa\">Least congested non-overlapping 2.4GHz channel (1/6/11)</small>';"
"  drawChart(data);"
"  const list=data.networks.sort((a,b)=>b.rssi-a.rssi);"
"  document.getElementById('netlist').innerHTML=list.map(n=>{"
"    const pct=rssiPct(n.rssi),col=rssiColor(n.rssi);"
"    return '<div class=\"bar-wrap\">'"
"      +'<div class=\"bar-label\"><span>'+(n.ssid||'(hidden)')+authLabel(n.authmode)+'</span>'"
"      +'<span style=\"color:'+col+'\">'+n.rssi+'dBm &nbsp;CH'+n.channel+'</span></div>'"
"      +'<div class=\"bar-bg\"><div class=\"bar\" style=\"width:'+pct+'%;background:'+col+'\"></div></div>'"
"      +'</div>';"
"  }).join('');"
"  document.getElementById('status').textContent='Last scan: '+new Date().toLocaleTimeString();"
"}"
"async function refresh(){"
"  try{const r=await fetch('/scan');const d=await r.json();render(d);}"
"  catch(e){document.getElementById('status').textContent='Error: '+e;}"
"}"
"refresh();setInterval(refresh,10000);"
"</script></body></html>";

// ---------- GET / ----------
static esp_err_t handle_root(httpd_req_t *req) {
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, HTML, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

// ---------- GET /scan — hand-build JSON, no cJSON needed ----------
static esp_err_t handle_scan(httpd_req_t *req) {
    scan_result_t result = scanner_run();

    // Worst case: 20 networks * ~80 chars + wrapper = ~2KB, use 4KB to be safe
    char *buf = malloc(4096);
    if (!buf) {
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }

    int pos = 0;
    pos += snprintf(buf + pos, 4096 - pos,
        "{\"best_channel\":%d,\"networks\":[", result.best_channel);

    for (int i = 0; i < result.count; i++) {
        // Escape any quotes in SSID (rare but possible)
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

// ---------- Start server ----------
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