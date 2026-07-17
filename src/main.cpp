#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include "config.h"

#ifdef LANG_EN
const char LANG_CODE[] = "en";
#else
const char LANG_CODE[] = "fr";
#endif

// ==================== CONFIG ====================

IPAddress STATIC_IP(192, 168, 1, 250);
IPAddress GATEWAY(192, 168, 1, 254);
IPAddress SUBNET(255, 255, 255, 0);
IPAddress DNS(192, 168, 1, 254);

const int PWM_FREQ      = 25000;
const int PWM_RES       = 10;   // 10-bit (0-1023)

const int   PC_PORT     = 5200;
const int   POLL_MS     = 2000;
const int   HTTP_TIMEOUT = 3000;

const float    CURVE_TEMPS[6]    = {0, 50, 60, 70, 80, 90};
const uint8_t  CURVE_DEFAULT[6]  = {20, 30, 45, 60, 80, 100};
const uint32_t PC_STALE_MS       = 15000;
const uint32_t HIST_INTERVAL_MS  = 5000;
const int      HIST_LEN          = 360;

const int PWM_MAX = (1 << PWM_RES) - 1;

WebServer server(80);
Preferences prefs;
WiFiClient pcClient;

String rxBuf;
uint8_t curve[6];
float cpuTemp = NAN;
uint32_t lastPcData = 0;
bool pcOk = false;
bool autoMode = false;
uint8_t fanPct = 100;
uint32_t rpm = 0;

volatile uint32_t tachPulses = 0;
portMUX_TYPE tachMux = portMUX_INITIALIZER_UNLOCKED;

int16_t histTemp[HIST_LEN];
uint8_t histFan[HIST_LEN];
int histHead = 0, histCount = 0;

uint32_t tPoll = 0, tCtrl = 0, tRpm = 0, tHist = 0, tWifi = 0;

const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="%LANG%"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Ventilateur Noctua</title>
<style>
body{font-family:system-ui,sans-serif;background:#111;color:#eee;margin:0;padding:16px}
h1{font-size:1.3em}h2{font-size:1.05em;margin-top:24px}
.cards{display:flex;gap:12px;flex-wrap:wrap}
.card{background:#1d1d22;border-radius:10px;padding:12px 18px;min-width:110px}
.card .v{font-size:1.6em;font-weight:700}.card .l{color:#9aa;font-size:.8em}
canvas{background:#1d1d22;border-radius:10px;max-width:100%}
input{width:60px;background:#26262c;color:#eee;border:1px solid #444;border-radius:6px;padding:4px;text-align:center}
table{border-collapse:collapse}td,th{padding:4px 8px;text-align:center;color:#ccc}
button{background:#2563eb;color:#fff;border:0;border-radius:6px;padding:8px 16px;margin-top:8px;cursor:pointer}
#msg{margin-left:10px;color:#4ade80}
.legend span{margin-right:14px;font-size:.85em}
.dot{display:inline-block;width:10px;height:10px;border-radius:5px;margin-right:4px}
</style></head><body>
<h1 data-i="title"></h1>
<div class="cards">
<div class="card"><div class="v" id="vTemp">--</div><div class="l" data-i="temp"></div></div>
<div class="card"><div class="v" id="vFan">--</div><div class="l" data-i="fan"></div></div>
<div class="card"><div class="v" id="vRpm">--</div><div class="l">RPM</div></div>
<div class="card"><div class="v" id="vMode">--</div><div class="l" data-i="mode"></div></div>
<div class="card"><div class="v" id="vPc">--</div><div class="l" data-i="pc"></div></div>
</div>
<div style="margin-top:10px;color:#9aa;font-size:.85em">IPv4 : <span id="vIp4">--</span> &mdash; IPv6 : <span id="vIp6">--</span></div>
<h2 data-i="hist"></h2>
<div class="legend"><span><i class="dot" style="background:#f87171"></i><span data-i="legT"></span></span><span><i class="dot" style="background:#60a5fa"></i><span data-i="legF"></span></span></div>
<canvas id="hist" width="860" height="300"></canvas>
<h2 data-i="curve"></h2>
<canvas id="curveCv" width="430" height="220"></canvas>
<table><tr><th>Temp</th><td>0&deg;</td><td>50&deg;</td><td>60&deg;</td><td>70&deg;</td><td>80&deg;</td><td>90&deg;</td></tr>
<tr><th>%</th>
<td><input id="c0" type="number" min="0" max="100"></td>
<td><input id="c1" type="number" min="0" max="100"></td>
<td><input id="c2" type="number" min="0" max="100"></td>
<td><input id="c3" type="number" min="0" max="100"></td>
<td><input id="c4" type="number" min="0" max="100"></td>
<td><input id="c5" type="number" min="0" max="100"></td>
</tr></table>
<button onclick="saveCurve()" data-i="save"></button><span id="msg"></span>
<script>
const $=i=>document.getElementById(i);
const jget=async u=>(await fetch(u)).json();
const TPS=[0,50,60,70,80,90];
const I18N={
fr:{title:'Contr\u00f4le ventilateur Noctua',temp:'Temp CPU (\u00b0C)',fan:'Ventilateur (%)',mode:'Mode',pc:'Lien PC',hist:'Historique (30 min)',curve:'Courbe temp\u00e9rature \u2192 vitesse',save:'Enregistrer',saved:'Enregistr\u00e9',auto:'Auto',man:'Manuel',ok:'OK',lost:'Perdu',now:'maintenant',legT:'Temp\u00e9rature \u00b0C',legF:'Ventilateur %'},
en:{title:'Noctua fan control',temp:'CPU temp (\u00b0C)',fan:'Fan (%)',mode:'Mode',pc:'PC link',hist:'History (30 min)',curve:'Temperature \u2192 speed curve',save:'Save',saved:'Saved',auto:'Auto',man:'Manual',ok:'OK',lost:'Lost',now:'now',legT:'Temperature \u00b0C',legF:'Fan %'}};
const L=I18N['%LANG%']||I18N.fr;
document.title=L.title;
document.querySelectorAll('[data-i]').forEach(e=>e.textContent=L[e.dataset.i]);
async function tick(){try{const s=await jget('/api/status');
$('vTemp').textContent=s.temp==null?'--':s.temp.toFixed(1);
$('vFan').textContent=s.fan;
$('vRpm').textContent=s.rpm;
$('vMode').textContent=s.mode=='auto'?L.auto:L.man;
$('vPc').textContent=s.pc?L.ok:L.lost;
$('vPc').style.color=s.pc?'#4ade80':'#f87171';
$('vIp4').textContent=s.ip4;
$('vIp6').textContent=s.ip6;
}catch(e){}}
async function hist(){try{drawHist(await jget('/api/history'))}catch(e){}}
function axes(x,W,H,L,R,T,B,step){x.strokeStyle='#333';x.fillStyle='#8892a0';x.font='11px sans-serif';
for(let v=0;v<=100;v+=step){const y=T+(H-T-B)*(1-v/100);x.beginPath();x.moveTo(L,y);x.lineTo(W-R,y);x.stroke();x.fillText(v,6,y+4)}}
function drawHist(h){const cv=$('hist'),x=cv.getContext('2d'),W=cv.width,H=cv.height,L=34,R=8,T=8,B=20;
x.clearRect(0,0,W,H);axes(x,W,H,L,R,T,B,20);
const n=h.temp.length;if(!n)return;
const px=i=>L+(W-L-R)*(n<2?1:i/(n-1)),py=v=>T+(H-T-B)*(1-Math.min(Math.max(v,0),100)/100);
const line=(a,c)=>{x.strokeStyle=c;x.lineWidth=2;x.beginPath();let s=false;
for(let i=0;i<n;i++){const v=a[i];if(v==null){s=false;continue}s?x.lineTo(px(i),py(v)):x.moveTo(px(i),py(v));s=true}
x.stroke();x.lineWidth=1};
line(h.temp,'#f87171');line(h.fan,'#60a5fa');
x.fillStyle='#8892a0';x.fillText('-'+Math.round(n*h.interval/60)+' min',L,H-5);
x.fillText(L.now,W-R-62,H-5)}
function drawCurve(p){const cv=$('curveCv'),x=cv.getContext('2d'),W=cv.width,H=cv.height,L=30,R=8,T=8,B=20;
x.clearRect(0,0,W,H);axes(x,W,H,L,R,T,B,25);
x.fillStyle='#8892a0';for(let t=0;t<=90;t+=15){const xx=L+(W-L-R)*t/90;x.fillText(t+'\u00b0',xx-7,H-5)}
const X=t=>L+(W-L-R)*t/90,Y=v=>T+(H-T-B)*(1-v/100);
x.strokeStyle='#34d399';x.lineWidth=2;x.beginPath();
TPS.forEach((t,i)=>i?x.lineTo(X(t),Y(p[i])):x.moveTo(X(t),Y(p[i])));x.stroke();x.lineWidth=1;
x.fillStyle='#34d399';TPS.forEach((t,i)=>{x.beginPath();x.arc(X(t),Y(p[i]),4,0,7);x.fill()})}
const inputs=()=>TPS.map((t,i)=>Math.min(100,Math.max(0,+$('c'+i).value||0)));
async function loadCurve(){const c=await jget('/api/curve');c.points.forEach((v,i)=>$('c'+i).value=v);drawCurve(c.points)}
async function saveCurve(){const p=inputs();
await fetch('/api/curve',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:p.map((v,i)=>'c'+i+'='+v).join('&')});
$('msg').textContent=L.saved;setTimeout(()=>$('msg').textContent='',2000);drawCurve(p)}
document.addEventListener('input',e=>{if(/^c[0-5]$/.test(e.target.id))drawCurve(inputs())});
tick();hist();loadCurve();setInterval(tick,2000);setInterval(hist,10000);
</script></body></html>)rawliteral";

void IRAM_ATTR tachISR() {
  portENTER_CRITICAL_ISR(&tachMux);
  tachPulses++;
  portEXIT_CRITICAL_ISR(&tachMux);
}

void fanPwmInit() {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(PWM_PIN, PWM_FREQ, PWM_RES);
#else
  ledcSetup(0, PWM_FREQ, PWM_RES);
  ledcAttachPin(PWM_PIN, 0);
#endif
}

void fanPwmWrite(uint32_t duty) {
#ifdef PWM_INVERTED
  duty = PWM_MAX - duty;
#endif
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(PWM_PIN, duty);
#else
  ledcWrite(0, duty);
#endif
}

uint8_t curveInterp(float t) {
  if (isnan(t)) return 100;
  if (t <= CURVE_TEMPS[0]) return curve[0];
  for (int i = 1; i < 6; i++) {
    if (t <= CURVE_TEMPS[i]) {
      float f = (t - CURVE_TEMPS[i - 1]) / (CURVE_TEMPS[i] - CURVE_TEMPS[i - 1]);
      return (uint8_t)roundf(curve[i - 1] + f * (curve[i] - curve[i - 1]));
    }
  }
  return curve[5];
}

bool extractJson(String& buf, String& out) {
  int start = buf.indexOf('{');
  if (start < 0) { buf = ""; return false; }
  int depth = 0;
  for (int i = start; i < (int)buf.length(); i++) {
    char ch = buf[i];
    if (ch == '{') depth++;
    else if (ch == '}') {
      depth--;
      if (depth == 0) {
        out = buf.substring(start, i + 1);
        buf.remove(0, i + 1);
        return true;
      }
    }
  }
  if (start > 0) buf.remove(0, start);
  return false;
}

void parsePc(const String& s) {
  JsonDocument filter;
  filter["CpuInfo"]["fTemp"] = true;
  filter["CpuInfo"]["ucFahrenheit"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, s, DeserializationOption::Filter(filter))) return;
  JsonArray arr = doc["CpuInfo"]["fTemp"];
  if (arr.isNull() || arr.size() == 0) return;
  float sum = 0;
  int n = 0;
  for (JsonVariant v : arr) { sum += v.as<float>(); n++; }
  float t = sum / n;
  if (doc["CpuInfo"]["ucFahrenheit"].as<int>() == 1) t = (t - 32.0f) * 5.0f / 9.0f;
  cpuTemp = t;
  lastPcData = millis();
}

void pollPC() {
  if (WiFi.status() != WL_CONNECTED) return;
  if (!pcClient.connected()) {
    pcClient.stop();
    if (!pcClient.connect(PC_IP, PC_PORT, HTTP_TIMEOUT)) return;
    rxBuf = "";
  }
  while (pcClient.available()) {
    rxBuf += (char)pcClient.read();
    if (rxBuf.length() > 6000) rxBuf.remove(0, rxBuf.length() - 3000);
  }
  String obj, last;
  while (extractJson(rxBuf, obj)) last = obj;
  if (last.length()) parsePc(last);
}

void control() {
#ifdef SWITCH_TO_GND
  autoMode = digitalRead(SWITCH_PIN) == LOW;
#else
  autoMode = digitalRead(SWITCH_PIN) == HIGH;
#endif
  pcOk = !isnan(cpuTemp) && (millis() - lastPcData) < PC_STALE_MS;
  uint8_t pct;
  if (autoMode) {
    pct = pcOk ? curveInterp(cpuTemp) : 100;
  } else {
    uint32_t sum = 0;
    for (int i = 0; i < 8; i++) sum += analogRead(POT_PIN);
    pct = (uint8_t)((sum / 8) * 100UL / 4095UL);
#ifdef POT_INVERTED
    pct = 100 - pct;
#endif
  }
  fanPct = pct;
  fanPwmWrite((uint32_t)pct * PWM_MAX / 100);
}

void pushHistory() {
  histTemp[histHead] = pcOk ? (int16_t)roundf(cpuTemp * 10) : INT16_MIN;
  histFan[histHead] = fanPct;
  histHead = (histHead + 1) % HIST_LEN;
  if (histCount < HIST_LEN) histCount++;
}

void handleRoot() {
  String page = FPSTR(INDEX_HTML);
  page.replace("%LANG%", LANG_CODE);
  server.send(200, "text/html", page);
}

void handleStatus() {
  char tempStr[16];
  if (isnan(cpuTemp)) strcpy(tempStr, "null");
  else snprintf(tempStr, sizeof(tempStr), "%.1f", cpuTemp);
  char out[320];
  snprintf(out, sizeof(out),
           "{\"mode\":\"%s\",\"temp\":%s,\"fan\":%u,\"rpm\":%u,\"pc\":%s,\"rssi\":%d,"
           "\"ip4\":\"%s\",\"ip6\":\"%s\"}",
           autoMode ? "auto" : "manuel", tempStr, fanPct, rpm,
           pcOk ? "true" : "false", WiFi.RSSI(),
           WiFi.localIP().toString().c_str(),
           WiFi.localIPv6().toString().c_str());
  server.send(200, "application/json", out);
}

void handleHistory() {
  String out;
  out.reserve(histCount * 14 + 64);
  out = "{\"interval\":";
  out += String(HIST_INTERVAL_MS / 1000);
  out += ",\"temp\":[";
  int start = (histHead - histCount + HIST_LEN) % HIST_LEN;
  for (int i = 0; i < histCount; i++) {
    int idx = (start + i) % HIST_LEN;
    if (i) out += ',';
    if (histTemp[idx] == INT16_MIN) out += "null";
    else out += String(histTemp[idx] / 10.0f, 1);
  }
  out += "],\"fan\":[";
  for (int i = 0; i < histCount; i++) {
    int idx = (start + i) % HIST_LEN;
    if (i) out += ',';
    out += String(histFan[idx]);
  }
  out += "]}";
  server.send(200, "application/json", out);
}

void handleCurveGet() {
  String out = "{\"points\":[";
  for (int i = 0; i < 6; i++) {
    if (i) out += ',';
    out += String(curve[i]);
  }
  out += "]}";
  server.send(200, "application/json", out);
}

void handleCurveSet() {
  for (int i = 0; i < 6; i++) {
    String k = "c" + String(i);
    if (server.hasArg(k)) {
      uint8_t v = (uint8_t)constrain(server.arg(k).toInt(), 0, 100);
      curve[i] = v;
      prefs.putUChar(k.c_str(), v);
    }
  }
  handleCurveGet();
}

void setup() {
  Serial.begin(115200);
#ifdef SWITCH_TO_GND
  pinMode(SWITCH_PIN, INPUT_PULLUP);
#else
  pinMode(SWITCH_PIN, INPUT_PULLDOWN);
#endif
  pinMode(TACH_PIN, INPUT_PULLUP);
  pinMode(POT_PIN, INPUT);
  analogReadResolution(12);
  attachInterrupt(digitalPinToInterrupt(TACH_PIN), tachISR, FALLING);
  fanPwmInit();
  fanPwmWrite(PWM_MAX);
  for (int i = 0; i < HIST_LEN; i++) histTemp[i] = INT16_MIN;
  prefs.begin("fan", false);
  for (int i = 0; i < 6; i++) {
    curve[i] = prefs.getUChar(("c" + String(i)).c_str(), CURVE_DEFAULT[i]);
  }
  WiFi.mode(WIFI_STA);
  WiFi.config(STATIC_IP, GATEWAY, SUBNET, DNS);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connexion WiFi");
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) {
    delay(250);
    Serial.print('.');
  }
  Serial.println();
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());
  WiFi.enableIpV6();
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/history", HTTP_GET, handleHistory);
  server.on("/api/curve", HTTP_GET, handleCurveGet);
  server.on("/api/curve", HTTP_POST, handleCurveSet);
  server.begin();
  Serial.println("Serveur web OK");
}

void loop() {
  server.handleClient();
  uint32_t now = millis();
  if (now - tPoll >= (uint32_t)POLL_MS) {
    tPoll = now;
    pollPC();
  }
  if (now - tCtrl >= 200) {
    tCtrl = now;
    control();
  }
  if (now - tRpm >= 1000) {
    uint32_t elapsed = now - tRpm;
    tRpm = now;
    uint32_t p;
    portENTER_CRITICAL(&tachMux);
    p = tachPulses;
    tachPulses = 0;
    portEXIT_CRITICAL(&tachMux);
    rpm = (p * 30000UL) / elapsed;
  }
  if (now - tHist >= HIST_INTERVAL_MS) {
    tHist = now;
    pushHistory();
  }
  if (now - tWifi >= 10000) {
    tWifi = now;
    if (WiFi.status() != WL_CONNECTED) {
      WiFi.disconnect();
      WiFi.reconnect();
    }
  }
}
