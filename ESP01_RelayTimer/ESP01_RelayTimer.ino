/*
 ╔══════════════════════════════════════════════════════════════════╗
 ║          ESP-01 Relay Timer Controller — مؤقت الريلي الذكي       ║
 ║  GPIO2 → Relay (Active LOW)  |  AP Mode  |  EEPROM Storage       ║
 ║  Default: ON=1 min, OFF=120 min  |  Web UI on 192.168.4.1        ║
 ╚══════════════════════════════════════════════════════════════════╝

 التوصيل / Wiring:
   ESP-01 VCC   → 3.3V (منظّم مستقل — لا توصّل بـ5V مباشرة)
   ESP-01 GND   → GND
   ESP-01 CH_PD → 3.3V (ضروري للتشغيل)
   ESP-01 GPIO2 → IN  (مدخل موديول الريلي)
   Relay VCC    → 5V (إذا كان الموديول يحتاج 5V)
   Relay GND    → GND (مشترك مع ESP-01)
   GPIO0        → اترك طليقاً أو وصّله بـ3.3V عبر مقاومة 10kΩ (ضروري للتشغيل الطبيعي)
   TX / RX      → فقط أثناء البرمجة

 ملاحظة: معظم موديولات الريلي Active LOW (LOW = تشغيل)
          GPIO2 يبدأ HIGH عند الإقلاع → الريلي مطفأ عند التشغيل ✓
*/

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <EEPROM.h>

// ══════════════════════════════════════════
//  إعدادات الشبكة — Network Settings
// ══════════════════════════════════════════
const char* AP_SSID = "Prototype-Demo";
const char* AP_PASS = "ChangeThisDemoPassword";          // غيّرها إذا أردت

// ══════════════════════════════════════════
//  الدبوس — Pin
// ══════════════════════════════════════════
#define RELAY_PIN     2                    // GPIO2 — الأأمن لـ ESP-01
#define RELAY_ON      LOW                  // Active LOW relay
#define RELAY_OFF     HIGH

// ══════════════════════════════════════════
//  EEPROM Layout
// ══════════════════════════════════════════
#define EEPROM_SIZE   16
#define ADDR_ON_MIN   0                    // uint16_t  مدة التشغيل (دقائق)
#define ADDR_OFF_MIN  2                    // uint16_t  مدة الإيقاف (دقائق)
#define ADDR_MAGIC    8                    // uint32_t  رمز التحقق
#define MAGIC_VAL     0xA5C3F1B2UL        // قيمة التحقق من صحة EEPROM

// ══════════════════════════════════════════
//  حدود القيم — Value Limits
// ══════════════════════════════════════════
#define ON_MIN_DEFAULT    1               // دقيقة واحدة
#define OFF_MIN_DEFAULT   120             // ساعتان
#define ON_MIN_MAX        1440            // يوم كامل
#define OFF_MIN_MAX       10080           // أسبوع كامل
#define ON_MIN_MIN        1
#define OFF_MIN_MIN       1

// ══════════════════════════════════════════
//  متغيرات الحالة — State Variables
// ══════════════════════════════════════════
uint16_t      onMinutes          = ON_MIN_DEFAULT;
uint16_t      offMinutes         = OFF_MIN_DEFAULT;
bool          relayState         = false;
unsigned long phaseStartMs       = 0;
unsigned long phaseDurationMs    = 0;
uint32_t      cycleCount         = 0;    // عداد دورات التشغيل

ESP8266WebServer server(80);

// ══════════════════════════════════════════
//  EEPROM
// ══════════════════════════════════════════
void loadSettings() {
  EEPROM.begin(EEPROM_SIZE);
  uint32_t magic;
  EEPROM.get(ADDR_MAGIC, magic);
  if (magic == MAGIC_VAL) {
    uint16_t on, off;
    EEPROM.get(ADDR_ON_MIN, on);
    EEPROM.get(ADDR_OFF_MIN, off);
    // التحقق من المنطق
    if (on  >= ON_MIN_MIN  && on  <= ON_MIN_MAX)  onMinutes  = on;
    if (off >= OFF_MIN_MIN && off <= OFF_MIN_MAX) offMinutes = off;
  }
  // لا حاجة لـ EEPROM.end() — سنحتاجه لاحقاً
}

void saveSettings() {
  EEPROM.put(ADDR_ON_MIN,  onMinutes);
  EEPROM.put(ADDR_OFF_MIN, offMinutes);
  uint32_t m = MAGIC_VAL;
  EEPROM.put(ADDR_MAGIC, m);
  EEPROM.commit();
}

// ══════════════════════════════════════════
//  التحكم في الريلي — Relay Control
// ══════════════════════════════════════════
void setRelay(bool on) {
  relayState = on;
  digitalWrite(RELAY_PIN, on ? RELAY_ON : RELAY_OFF);
}

void startOnPhase() {
  setRelay(true);
  phaseStartMs    = millis();
  phaseDurationMs = (unsigned long)onMinutes * 60000UL;
  cycleCount++;
}

void startOffPhase() {
  setRelay(false);
  phaseStartMs    = millis();
  phaseDurationMs = (unsigned long)offMinutes * 60000UL;
}

// ══════════════════════════════════════════
//  حساب الوقت المتبقي
// ══════════════════════════════════════════
unsigned long getRemaining() {
  unsigned long elapsed = millis() - phaseStartMs;
  if (elapsed >= phaseDurationMs) return 0;
  return phaseDurationMs - elapsed;
}

unsigned long getElapsed() {
  return millis() - phaseStartMs;
}

// ══════════════════════════════════════════
//  JSON للحالة — Status JSON
// ══════════════════════════════════════════
String buildStatusJSON() {
  unsigned long remMs   = getRemaining();
  unsigned long remSec  = remMs / 1000;
  unsigned long remMin  = remSec / 60;
  remSec                = remSec % 60;
  unsigned long remHr   = remMin / 60;
  remMin                = remMin % 60;

  unsigned long elMs    = getElapsed();
  unsigned long elSec   = elMs / 1000;
  unsigned long elMin   = elSec / 60;
  elSec                 = elSec % 60;

  // حساب نسبة التقدم (0–100)
  uint8_t progress = 0;
  if (phaseDurationMs > 0) {
    unsigned long el = getElapsed();
    if (el >= phaseDurationMs) progress = 100;
    else progress = (uint8_t)((el * 100UL) / phaseDurationMs);
  }

  String j = "{";
  j += "\"relay\":"    + String(relayState ? "true" : "false") + ",";
  j += "\"onMin\":"    + String(onMinutes)  + ",";
  j += "\"offMin\":"   + String(offMinutes) + ",";
  j += "\"remHr\":"    + String(remHr)      + ",";
  j += "\"remMin\":"   + String(remMin)     + ",";
  j += "\"remSec\":"   + String(remSec)     + ",";
  j += "\"elMin\":"    + String(elMin)      + ",";
  j += "\"elSec\":"    + String(elSec)      + ",";
  j += "\"progress\":" + String(progress)   + ",";
  j += "\"cycles\":"   + String(cycleCount) + ",";
  j += "\"uptime\":"   + String(millis()/1000);
  j += "}";
  return j;
}

// ══════════════════════════════════════════
//  صفحة HTML — Embedded Web Page
// ══════════════════════════════════════════
const char PAGE_HTML[] PROGMEM = R"HTMLRAW(
<!DOCTYPE html>
<html lang="ar" dir="rtl">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1">
<title>مؤقّت الريلي الذكي</title>
<style>

:root{
  --bg:#0a0e1a;--bg2:#0d1425;--card:#111827;--card2:#161e30;
  --border:#1e2d45;--border2:#253550;
  --on:#00ffa3;--on2:#00c97a;--on-glow:#00ffa340;
  --off:#ff4757;--off2:#cc2f3d;--off-glow:#ff475740;
  --accent:#00d4ff;--accent2:#0099cc;
  --warn:#ffb300;--warn2:#e65c00;
  --text:#e8f0fe;--text2:#8899bb;--text3:#5a6e8f;
  --radius:16px;--radius-sm:10px;
}
*{box-sizing:border-box;margin:0;padding:0;-webkit-tap-highlight-color:transparent}
html{scroll-behavior:smooth}
body{
  font-family:'Cairo',sans-serif;background:var(--bg);color:var(--text);
  min-height:100vh;padding:16px;
  background-image:
    radial-gradient(ellipse 60% 40% at 50% -10%,#00d4ff12 0%,transparent 70%),
    radial-gradient(ellipse 40% 30% at 80% 90%,#00ffa308 0%,transparent 60%);
}
.wrap{max-width:440px;margin:0 auto}

/* Header */
.hdr{text-align:center;padding:20px 0 12px;position:relative}
.hdr-title{font-size:1.55em;font-weight:900;letter-spacing:-0.5px;
  background:linear-gradient(135deg,#00d4ff,#00ffa3);
  -webkit-background-clip:text;-webkit-text-fill-color:transparent;background-clip:text}
.hdr-sub{font-size:.78em;color:var(--text3);margin-top:4px}
.hdr-dot{
  width:8px;height:8px;border-radius:50%;display:inline-block;
  margin-left:6px;vertical-align:middle;background:var(--on);
  box-shadow:0 0 8px var(--on);animation:blink 1.8s ease-in-out infinite
}
.hdr-dot.off{background:var(--off);box-shadow:0 0 8px var(--off);animation:none}
@keyframes blink{0%,100%{opacity:1;transform:scale(1)}50%{opacity:.4;transform:scale(.85)}}

/* Cards */
.card{
  background:var(--card);border:1px solid var(--border);
  border-radius:var(--radius);padding:20px;margin-bottom:14px;
  box-shadow:0 4px 24px rgba(0,0,0,.4);transition:border-color .3s
}
.card:hover{border-color:var(--border2)}
.card-title{
  font-size:.78em;font-weight:700;color:var(--text3);
  text-transform:uppercase;letter-spacing:1px;
  margin-bottom:14px;display:flex;align-items:center;gap:7px
}
.card-title::before{
  content:'';width:3px;height:14px;border-radius:2px;
  background:var(--accent);display:inline-block;flex-shrink:0
}

/* Main Status */
.status-wrap{display:flex;flex-direction:column;align-items:center;padding:8px 0 4px}
.ring-wrap{position:relative;width:164px;height:164px;margin-bottom:16px}
.ring-svg{width:164px;height:164px;transform:rotate(-90deg)}
.ring-bg{fill:none;stroke:var(--border);stroke-width:8}
.ring-prog{
  fill:none;stroke-width:8;stroke-linecap:round;
  stroke-dasharray:440;stroke-dashoffset:440;
  transition:stroke-dashoffset .8s cubic-bezier(.4,0,.2,1),stroke .5s
}
.ring-inner{
  position:absolute;inset:0;display:flex;flex-direction:column;
  align-items:center;justify-content:center;text-align:center
}
.phase-label{
  font-size:.65em;font-weight:700;letter-spacing:2px;
  text-transform:uppercase;margin-bottom:4px;transition:color .5s
}
.big-time{font-size:2em;font-weight:900;letter-spacing:-1px;line-height:1;transition:color .5s}
.big-time-sub{font-size:.7em;color:var(--text3);margin-top:3px}
.state-badge{
  padding:6px 20px;border-radius:30px;font-size:.85em;font-weight:700;
  letter-spacing:.5px;transition:all .5s
}
.state-badge.on{
  background:rgba(0,255,163,.12);color:var(--on);
  border:1px solid rgba(0,255,163,.3);box-shadow:0 0 20px var(--on-glow)
}
.state-badge.off{
  background:rgba(255,71,87,.12);color:var(--off);
  border:1px solid rgba(255,71,87,.3);box-shadow:0 0 20px var(--off-glow)
}

/* Stats Row */
.stats-row{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;margin-top:4px}
.stat-box{
  background:var(--card2);border:1px solid var(--border);
  border-radius:var(--radius-sm);padding:10px 6px;text-align:center
}
.stat-val{font-size:1.1em;font-weight:700;color:var(--accent)}
.stat-lbl{font-size:.65em;color:var(--text3);margin-top:2px;line-height:1.3}

/* Progress Bar */
.pbar-wrap{margin-top:14px}
.pbar-row{display:flex;justify-content:space-between;
  font-size:.72em;color:var(--text3);margin-bottom:5px}
.pbar{height:6px;background:var(--border);border-radius:4px;overflow:hidden}
.pbar-fill{
  height:100%;border-radius:4px;
  background:linear-gradient(90deg,var(--accent),var(--on));
  transition:width .8s cubic-bezier(.4,0,.2,1);width:0%
}

/* Inputs */
.inp-row{display:flex;align-items:center;gap:10px;margin-bottom:12px}
.inp-icon{
  width:36px;height:36px;border-radius:9px;
  display:flex;align-items:center;justify-content:center;
  font-size:1.1em;flex-shrink:0
}
.inp-icon.grn{background:rgba(0,255,163,.12);color:var(--on)}
.inp-icon.red{background:rgba(255,71,87,.12);color:var(--off)}
.inp-lbl-wrap{flex:1}
.inp-lbl{font-size:.8em;color:var(--text2);display:block;margin-bottom:3px}
.inp-sublbl{font-size:.68em;color:var(--text3)}
input[type=number]{
  width:90px;padding:9px 10px;border-radius:var(--radius-sm);
  border:1px solid var(--border2);background:var(--card2);
  color:var(--text);font-size:.95em;font-family:inherit;
  text-align:center;outline:none;transition:border-color .2s,box-shadow .2s
}
input[type=number]:focus{border-color:var(--accent);box-shadow:0 0 0 3px rgba(0,212,255,.15)}
input[type=number]::-webkit-inner-spin-button{opacity:1;cursor:pointer}

/* Buttons */
.btn{
  width:100%;padding:13px;border:none;border-radius:var(--radius-sm);
  font-family:inherit;font-size:.95em;font-weight:700;cursor:pointer;
  display:flex;align-items:center;justify-content:center;gap:8px;
  transition:all .2s;letter-spacing:.3px;margin-top:4px
}
.btn:active{transform:scale(.97)}
.btn-save{
  background:linear-gradient(135deg,var(--accent2),var(--accent));
  color:#000;box-shadow:0 4px 20px rgba(0,212,255,.25)
}
.btn-save:hover{box-shadow:0 4px 28px rgba(0,212,255,.4)}
.btn-force{
  background:linear-gradient(135deg,var(--warn2),var(--warn));
  color:#000;box-shadow:0 4px 20px rgba(255,179,0,.25)
}
.btn-force:hover{box-shadow:0 4px 28px rgba(255,179,0,.4)}
.btn span{font-size:1.1em}

/* Divider */
.divider{height:1px;background:var(--border);margin:14px 0}

/* Toast */
.toast{
  position:fixed;bottom:24px;left:50%;transform:translateX(-50%) translateY(20px);
  padding:11px 22px;border-radius:30px;font-size:.85em;font-weight:600;
  opacity:0;pointer-events:none;z-index:999;transition:all .3s;white-space:nowrap
}
.toast.show{opacity:1;transform:translateX(-50%) translateY(0)}
.toast.ok{background:#00c97a;color:#000}
.toast.err{background:var(--off);color:#fff}
.toast.warn{background:var(--warn);color:#000}

/* Conn indicator */
.conn{
  position:fixed;top:12px;left:12px;
  width:10px;height:10px;border-radius:50%;background:#333;
  transition:background .5s,box-shadow .5s
}
.conn.live{background:#00ffa3;box-shadow:0 0 8px #00ffa3}
.conn.dead{background:#ff4757}
</style>
</head>
<body>
<div class="conn" id="conn"></div>
<div class="wrap">

  <!-- Header -->
  <div class="hdr">
    <div class="hdr-title">مؤقّت الريلي الذكي</div>
    <div class="hdr-sub">ESP-01 Smart Timer&nbsp;<span class="hdr-dot off" id="hdDot"></span></div>
  </div>

  <!-- Status Card -->
  <div class="card">
    <div class="card-title">الحالة الراهنة</div>
    <div class="status-wrap">
      <div class="ring-wrap">
        <svg class="ring-svg" viewBox="0 0 164 164">
          <circle class="ring-bg" cx="82" cy="82" r="70"/>
          <circle class="ring-prog" id="ringProg" cx="82" cy="82" r="70"/>
        </svg>
        <div class="ring-inner">
          <div class="phase-label" id="phaseLabel">إيقاف</div>
          <div class="big-time" id="bigTime">--:--</div>
          <div class="big-time-sub">الوقت المتبقي</div>
        </div>
      </div>
      <div class="state-badge off" id="stateBadge">متوقف</div>
      <div class="pbar-wrap" style="width:100%;margin-top:14px">
        <div class="pbar-row">
          <span id="elapsedLbl">منذ 0:00</span>
          <span id="progPct">0%</span>
        </div>
        <div class="pbar"><div class="pbar-fill" id="pbarFill"></div></div>
      </div>
    </div>
    <div class="stats-row" style="margin-top:14px">
      <div class="stat-box">
        <div class="stat-val" id="statCycles">0</div>
        <div class="stat-lbl">دورات التشغيل</div>
      </div>
      <div class="stat-box">
        <div class="stat-val" id="statOn">1</div>
        <div class="stat-lbl">مدة التشغيل<br>(دقيقة)</div>
      </div>
      <div class="stat-box">
        <div class="stat-val" id="statOff">120</div>
        <div class="stat-lbl">مدة الإيقاف<br>(دقيقة)</div>
      </div>
    </div>
  </div>

  <!-- Settings Card -->
  <div class="card">
    <div class="card-title">ضبط المؤقت</div>
    <div class="inp-row">
      <div class="inp-icon grn">⚡</div>
      <div class="inp-lbl-wrap">
        <span class="inp-lbl">مدة التشغيل</span>
        <span class="inp-sublbl">بالدقائق (1 – 1440)</span>
      </div>
      <input type="number" id="inpOn" min="1" max="1440" value="1">
    </div>
    <div class="inp-row">
      <div class="inp-icon red">⏸</div>
      <div class="inp-lbl-wrap">
        <span class="inp-lbl">مدة الإيقاف</span>
        <span class="inp-sublbl">بالدقائق (1 – 10080)</span>
      </div>
      <input type="number" id="inpOff" min="1" max="10080" value="120">
    </div>
    <button class="btn btn-save" id="btnSave" onclick="saveSettings()">
      <span>💾</span> حفظ في الذاكرة
    </button>
  </div>

  <!-- Force Card -->
  <div class="card">
    <div class="card-title">التحكم الفوري</div>
    <button class="btn btn-force" onclick="forceOn()">
      <span>⚡</span> تشغيل فوري &amp; تصفير العداد
    </button>
  </div>

</div><!-- wrap -->

<div class="toast" id="toast"></div>

<script>
const CIRC=2*Math.PI*70;  // محيط دائرة r=70
let lastRelay=null;

function pad(n){return n<10?'0'+n:n}

function fmt(hr,mn,sc){
  if(hr>0)return hr+':'+pad(mn)+':'+pad(sc);
  return pad(mn)+':'+pad(sc);
}

function setConn(ok){
  document.getElementById('conn').className='conn '+(ok?'live':'dead');
}

function applyState(d){
  const on=d.relay;
  // عناصر DOM
  const dot   =document.getElementById('hdDot');
  const badge =document.getElementById('stateBadge');
  const phase =document.getElementById('phaseLabel');
  const bt    =document.getElementById('bigTime');
  const ring  =document.getElementById('ringProg');
  const fill  =document.getElementById('pbarFill');
  const pct   =document.getElementById('progPct');
  const el    =document.getElementById('elapsedLbl');

  // حساب offset الحلقة (440 = لا شيء، 0 = ممتلئ)
  const off440=CIRC*(1-d.progress/100);
  ring.style.strokeDashoffset=off440;
  ring.style.stroke=on?'#00ffa3':'#ff4757';

  // الشارة
  badge.textContent=on?'يعمل الآن':'متوقف';
  badge.className='state-badge '+(on?'on':'off');
  phase.textContent=on?'تشغيل':'إيقاف';
  phase.style.color=on?'#00ffa3':'#ff4757';
  bt.style.color=on?'#00ffa3':'#ff4757';

  // النقطة في الرأس
  dot.className='hdr-dot '+(on?'':'off');

  // الوقت المتبقي
  bt.textContent=fmt(d.remHr,d.remMin,d.remSec);

  // شريط التقدم
  fill.style.width=d.progress+'%';
  fill.style.background=on?
    'linear-gradient(90deg,#00c97a,#00ffa3)':
    'linear-gradient(90deg,#cc2f3d,#ff4757)';
  pct.textContent=d.progress+'%';

  // منذ / elapsed
  el.textContent='منذ '+pad(d.elMin)+':'+pad(d.elSec);

  // الإحصائيات
  document.getElementById('statCycles').textContent=d.cycles;
  document.getElementById('statOn').textContent=d.onMin;
  document.getElementById('statOff').textContent=d.offMin;

  // تحديث حقول الإدخال فقط إذا تغيرت القيم من الجهاز
  const iOn=document.getElementById('inpOn');
  const iOff=document.getElementById('inpOff');
  if(document.activeElement!==iOn)  iOn.value=d.onMin;
  if(document.activeElement!==iOff) iOff.value=d.offMin;
}

function fetchStatus(){
  fetch('/status',{cache:'no-store'})
    .then(r=>r.json())
    .then(d=>{
      setConn(true);
      applyState(d);
    })
    .catch(()=>setConn(false));
}

function toast(msg,type){
  const t=document.getElementById('toast');
  t.textContent=msg;
  t.className='toast show '+(type||'ok');
  clearTimeout(t._tid);
  t._tid=setTimeout(()=>t.className='toast',2800);
}

function saveSettings(){
  const on=parseInt(document.getElementById('inpOn').value)||0;
  const off=parseInt(document.getElementById('inpOff').value)||0;
  if(on<1||on>1440){toast('مدة التشغيل: 1–1440 دقيقة','err');return}
  if(off<1||off>10080){toast('مدة الإيقاف: 1–10080 دقيقة','err');return}
  const btn=document.getElementById('btnSave');
  btn.disabled=true;btn.textContent='جاري الحفظ...';
  fetch('/set?on='+on+'&off='+off,{cache:'no-store'})
    .then(r=>r.json())
    .then(d=>{
      if(d.ok)toast('✅ تم الحفظ في الذاكرة بنجاح');
      else toast('❌ فشل الحفظ','err');
    })
    .catch(()=>toast('❌ تعذّر الاتصال','err'))
    .finally(()=>{btn.disabled=false;btn.innerHTML='<span>💾</span> حفظ في الذاكرة'});
}

function forceOn(){
  fetch('/force',{cache:'no-store'})
    .then(r=>r.json())
    .then(d=>{
      if(d.ok)toast('⚡ تم التشغيل الفوري!','warn');
      else toast('❌ فشلت العملية','err');
    })
    .catch(()=>toast('❌ تعذّر الاتصال','err'));
}

// تحديث كل ثانية
setInterval(fetchStatus,1000);
fetchStatus();
</script>
</body>
</html>
)HTMLRAW";

// ══════════════════════════════════════════
//  معالجات الطلبات — Request Handlers
// ══════════════════════════════════════════
void handleRoot() {
  server.sendHeader("Cache-Control", "no-cache, no-store");
  server.send_P(200, "text/html; charset=utf-8", PAGE_HTML);
}

void handleStatus() {
  server.sendHeader("Cache-Control", "no-cache");
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "application/json", buildStatusJSON());
}

void handleSet() {
  bool changed = false;

  if (server.hasArg("on")) {
    int val = server.arg("on").toInt();
    if (val >= ON_MIN_MIN && val <= ON_MIN_MAX) {
      onMinutes = (uint16_t)val;
      changed = true;
    }
  }
  if (server.hasArg("off")) {
    int val = server.arg("off").toInt();
    if (val >= OFF_MIN_MIN && val <= OFF_MIN_MAX) {
      offMinutes = (uint16_t)val;
      changed = true;
    }
  }

  if (changed) {
    saveSettings();
    // تحديث مدة المرحلة الحالية فوراً
    if (relayState)
      phaseDurationMs = (unsigned long)onMinutes * 60000UL;
    else
      phaseDurationMs = (unsigned long)offMinutes * 60000UL;
  }

  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "application/json", "{\"ok\":true}");
}

void handleForce() {
  startOnPhase();
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "application/json", "{\"ok\":true}");
}

void handle404() {
  server.sendHeader("Location", "/", true);
  server.send(302, "text/plain", "Redirect");
}

// ══════════════════════════════════════════
//  Setup
// ══════════════════════════════════════════
void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println(F("\n\n=== ESP-01 Relay Timer ==="));

  // الريلي
  pinMode(RELAY_PIN, OUTPUT);
  setRelay(false);                          // مطفأ عند الإقلاع

  // تحميل الإعدادات
  loadSettings();
  Serial.printf("Settings: ON=%u min, OFF=%u min\n", onMinutes, offMinutes);

  // إعداد AP
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  IPAddress ip = WiFi.softAPIP();
  Serial.print(F("AP IP: ")); Serial.println(ip);
  Serial.println(F("Web UI: http://192.168.4.1"));

  // المسارات
  server.on("/",       handleRoot);
  server.on("/status", handleStatus);
  server.on("/set",    handleSet);
  server.on("/force",  handleForce);
  server.onNotFound(handle404);
  server.begin();
  Serial.println(F("HTTP server started."));

  // البدء بمرحلة الإيقاف
  startOffPhase();
}

// ══════════════════════════════════════════
//  Loop
// ══════════════════════════════════════════
void loop() {
  server.handleClient();

  // إدارة الوقت (millis overflow-safe)
  unsigned long elapsed = millis() - phaseStartMs;

  if (elapsed >= phaseDurationMs) {
    if (relayState) {
      Serial.println(F("Phase: OFF"));
      startOffPhase();
    } else {
      Serial.println(F("Phase: ON"));
      startOnPhase();
    }
  }

  // تغذية watchdog (اختياري على ESP8266)
  yield();
}
