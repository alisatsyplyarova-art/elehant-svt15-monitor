// WEB-интерфейс (встроенный WebServer, обработка в loop()):
//   /            таблица счётчиков (обновляется раз в 5 сек)
//   /api/meters  те же данные в JSON
//   /wifi        точка доступа и домашний Wi-Fi
//   /api/scan    поиск Wi-Fi сетей (асинхронно)
#pragma once
#include <stdarg.h>
#include <WebServer.h>
#include "monitor_common.h"
#include "monitor_meters.h"
#include "monitor_wifi.h"
#include "monitor_time.h"
#include "monitor_history.h"
#include "monitor_alarms.h"
#include "monitor_mcfg.h"
#include "monitor_telegram.h"
#include "monitor_qrjs.h"

// Одна вёрстка для телефона и компьютера. Всё внутри прошивки: через точку доступа интернета нет,
// поэтому внешних шрифтов, картинок и библиотек быть не должно.
static const char SVT_PAGE_STYLE[] = R"rawliteral(<style>
:root{color-scheme:light dark;--bg:#f2f4f7;--card:#fff;--fg:#16191d;--mut:#5d6570;--line:#dfe3e8;--ok:#157a3c;--warn:#8a5a00;--bad:#c22630;--acc:#1f5fbf;--sec:#e6ecf5;--tot:#147850;--hot:#b4500f;--cold:#1b65a6;--old:#69727d;--gh:#b4500f;--gc:#1b65a6;--gt:#147850}
@media(prefers-color-scheme:dark){:root{--bg:#0f1215;--card:#1a1f24;--fg:#eceff2;--mut:#9ba5b0;--line:#2d343c;--ok:#4cc274;--warn:#e0a83a;--bad:#ff7b78;--acc:#2f6fd0;--sec:#28313c;--gh:#d06a28;--gc:#3987e5;--gt:#2f9e6d}}
*{box-sizing:border-box}[hidden]{display:none!important}
html{-webkit-text-size-adjust:100%}
body{margin:0;padding:12px 12px calc(84px + env(safe-area-inset-bottom));font:16px/1.4 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;background:var(--bg);color:var(--fg);overflow-wrap:anywhere}
main{max-width:620px;margin:0 auto}
h1{font-size:22px;line-height:1.25;margin:4px 0 12px}
h2{font-size:17px;margin:0 0 8px}
p{margin:8px 0}
a{color:var(--acc)}
@media(prefers-color-scheme:dark){a{color:#8ab8ff}}
nav{position:fixed;left:0;right:0;bottom:0;z-index:5;display:flex;background:var(--card);border-top:1px solid var(--line);padding:0 4px env(safe-area-inset-bottom)}
nav a{flex:1;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:3px;min-height:60px;color:var(--mut);text-decoration:none;font-size:12px}
nav a.on{color:var(--fg);font-weight:600;box-shadow:inset 0 3px var(--acc)}
svg.i{width:24px;height:24px;fill:none;stroke:currentColor;stroke-width:2;stroke-linecap:round;stroke-linejoin:round}
.back{display:inline-flex;align-items:center;min-height:44px;margin:-6px 0 0;padding-right:12px;text-decoration:none}
.card,details{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:14px;margin:0 0 12px}
.mut{color:var(--mut);font-size:14px}
.msg{border-left:4px solid var(--ok);font-weight:600}.msg.err{border-color:var(--bad)}
.top{display:flex;align-items:center;gap:8px;justify-content:space-between;margin-bottom:10px}
.pill{flex:none;font-size:13px;font-weight:600;padding:4px 10px;border-radius:12px;background:var(--sec)}
.l0{color:var(--ok)}.l1{color:var(--warn)}.l2{color:var(--bad)}
.two{display:grid;grid-template-columns:1fr 1fr;gap:8px}.two>*{min-width:0}
.val{border-radius:10px;padding:9px 11px;color:#fff;background:var(--old);font-size:13px;min-width:0}
.val b{display:block;font-size:clamp(20px,6.4vw,27px);line-height:1.25;font-variant-numeric:tabular-nums}
.val small{font-size:13px;font-weight:400}
.c0{background:var(--tot)}.c1{background:var(--hot)}.c2{background:var(--cold)}
.line{grid-column:1/-1;display:flex;justify-content:space-between;align-items:center}.two .line b{font-size:20px}
.facts{display:grid;grid-template-columns:repeat(3,1fr);gap:10px 8px;margin-top:12px;font-size:15px}
.bat{display:inline-block;position:relative;width:28px;height:14px;border:2px solid;border-radius:4px;padding:1px;margin-right:8px;vertical-align:-2px}.bat:after{content:"";position:absolute;right:-5px;top:2px;width:3px;height:6px;border-radius:0 2px 2px 0;background:currentColor}.bat i{display:block;height:100%;min-width:2px;border-radius:1px;background:currentColor}
.facts span{display:block;font-size:12px;color:var(--mut)}
.kv{display:flex;justify-content:space-between;gap:14px;padding:7px 0;border-bottom:1px solid var(--line)}.kv:last-child{border:0}.kv span{color:var(--mut)}.kv b{text-align:right;font-weight:600}
.list{padding:0 14px}
.list a{display:flex;align-items:center;justify-content:space-between;gap:12px;min-height:60px;padding:9px 0;color:var(--fg);text-decoration:none;border-bottom:1px solid var(--line)}.list a:last-child{border:0}
.list a:after{content:"";flex:none;width:8px;height:8px;border:solid var(--mut);border-width:2px 2px 0 0;transform:rotate(45deg);margin-right:3px}
.list .mut{display:block}
summary{font-size:17px;font-weight:600;cursor:pointer;margin:-14px;padding:15px 14px}details[open] summary{margin-bottom:0}
label{display:block;margin:12px 0 5px;font-size:15px}
input,select,button{font:inherit;color:inherit}
input,select{width:100%;min-height:48px;padding:10px 12px;border:1px solid var(--mut);border-radius:10px;background:var(--bg);margin:0;min-width:0}
input[type=date],input[type=datetime-local]{-webkit-appearance:none;appearance:none;padding:10px 8px}
.ck{display:flex;align-items:center;gap:12px;min-height:48px;margin:0;font-size:16px;cursor:pointer}
.ck input{-webkit-appearance:none;appearance:none;flex:none;order:2;margin-left:auto;position:relative;width:50px;height:30px;min-height:0;padding:0;border:0;border-radius:15px;background:var(--old);cursor:pointer}
.ck input:after{content:"";position:absolute;top:3px;left:3px;width:24px;height:24px;border-radius:12px;background:#fff;transition:left .15s}
.ck input:checked{background:var(--ok)}.ck input:checked:after{left:23px}
@media(prefers-color-scheme:dark){.ck input:checked{background:#218a48}}
.ck input[type=radio]{order:0;margin:0;width:26px;height:26px;border:2px solid var(--mut);background:none}
.ck input[type=radio]:after{display:none}.ck input[type=radio]:checked{border:8px solid var(--acc);background:#fff}
.num{display:flex;align-items:center;justify-content:space-between;gap:12px;margin:0 0 8px;color:var(--mut)}.num input{flex:none;width:104px;text-align:right;color:var(--fg)}
.th{border-bottom:1px solid var(--line);padding:4px 0}
button,.btn{display:flex;align-items:center;justify-content:center;width:100%;min-height:50px;padding:10px 14px;margin:12px 0 0;border:0;border-radius:12px;background:var(--acc);color:#fff;font-weight:600;text-align:center;text-decoration:none;cursor:pointer}
.sec{background:var(--sec);color:var(--fg)}.red{background:#c22630}
button:active,.btn:active{opacity:.75}button[disabled]{opacity:.5}
:focus-visible{outline:3px solid #6aa5ff;outline-offset:2px}
.chips{display:flex;gap:8px;margin-bottom:10px}.chips button{margin:0;min-height:46px;padding:8px 2px;font-size:15px}
.nets button{justify-content:space-between;margin-top:8px;text-align:left;font-weight:400}
.seg{display:flex;gap:4px;background:var(--sec);border-radius:12px;padding:3px}.seg button{margin:0;min-height:44px;background:none;color:var(--fg);font-weight:400}.seg .on{background:var(--card);font-weight:600}
.day{display:flex;align-items:center;justify-content:space-between;margin-top:8px}.day button{width:52px;min-height:44px;margin:0;font-size:22px}
#gr{overflow-x:auto}#gr svg{display:block}#gr text{font-size:12px;fill:var(--mut)}#gr line{stroke:var(--line)}
.hit{fill:transparent;-webkit-tap-highlight-color:transparent;cursor:pointer}.hit:focus{outline:none}.b.dim{opacity:.4}
.rd{margin:12px 0 8px;min-height:72px}.rd b{font-size:20px;font-variant-numeric:tabular-nums}.rd div{display:flex;flex-wrap:wrap;gap:2px 16px;font-size:14px}
.sw{display:inline-block;width:10px;height:10px;border-radius:3px;margin-right:6px}
table{border-collapse:collapse;width:100%;font-size:15px}
.kh,.kc,.kt{border-left:5px solid var(--gh)}.kc{border-left-color:var(--gc)}.kt{border-left-color:var(--gt)}
#qr{width:200px;max-width:100%;background:#fff;padding:6px;margin:12px auto}
@media(max-width:699px){
#ht thead{display:none}#ht,#ht tbody{display:block}
#ht tr{display:grid;grid-template-columns:repeat(4,auto);justify-content:space-between;gap:3px 8px;padding:10px 0;border-bottom:1px solid var(--line)}
#ht td{grid-column:span 2}
#ht td:nth-child(2){text-align:right;color:var(--mut);font-size:14px}
#ht td:nth-child(3),#ht td:nth-child(4){font-size:19px;font-weight:700;font-variant-numeric:tabular-nums}
#ht .kh,#ht .kc,#ht .kt{padding-left:9px}#ht .no{visibility:hidden}
#ht td:nth-child(n+3):before{content:attr(data-l);display:block;font-size:12px;font-weight:400;color:var(--mut)}
#ht td:nth-child(n+5){grid-column:span 1;font-size:13px}
}
@media(min-width:700px){
body{padding:76px 20px 32px}nav{bottom:auto;top:0;justify-content:center;border:0;border-bottom:1px solid var(--line)}
nav a{flex:0 0 auto;flex-direction:row;min-height:54px;padding:0 18px;font-size:15px}nav a.on{box-shadow:inset 0 -3px var(--acc)}
main.wide{max-width:980px}.facts{grid-template-columns:repeat(5,1fr)}
th,td{padding:8px 6px;border-bottom:1px solid var(--line);text-align:left}th{font-size:13px;color:var(--mut)}
}
</style>)rawliteral";

// Если время на плате не установлено или расходится больше чем на 60 минут, браузер передаёт своё
#define SVT_SYNC_JS \
  "(async()=>{try{const r=await(await fetch('/api/time')).json();const n=Math.floor(Date.now()/1000);" \
  "if(!r.valid||Math.abs(r.epoch-n)>3600){await fetch('/api/time',{method:'POST'," \
  "headers:{'Content-Type':'application/x-www-form-urlencoded'}," \
  "body:'epoch='+n+'&tz='+(-new Date().getTimezoneOffset())});}}catch(e){}})();"

// Кнопка отправки гаснет после нажатия: ответ может идти несколько секунд, второе нажатие не нужно
#define SVT_FORM_JS \
  "document.addEventListener('submit',e=>{const b=e.submitter;if(b)setTimeout(()=>{b.disabled=true},0)});" \
  "addEventListener('pageshow',e=>{if(e.persisted)document.querySelectorAll('button[disabled]').forEach(b=>b.disabled=false)});"

static const char SVT_PAGE_MAIN[] = R"rawliteral(<!doctype html>
<html lang="ru"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>Monitor Elehant</title>
)rawliteral";

// Меню: четыре раздела, на телефоне внизу под пальцем, на широком экране сверху
enum SvtTab : uint8_t { TAB_METERS = 0, TAB_ALARMS, TAB_HISTORY, TAB_SETTINGS, TAB_COUNT };
struct SvtNavItem { const char* url; const char* name; const char* icon; };
static const SvtNavItem SVT_NAV[TAB_COUNT] = {
  {"/", "Счётчики", "<path d=\"M12 3s7 7 7 11a7 7 0 0 1-14 0c0-4 7-11 7-11z\"/>"},
  {"/alarms", "Тревоги", "<path d=\"M6 16v-5a6 6 0 0 1 12 0v5l2 2H4zM10 21h4\"/>"},
  {"/history", "История", "<path d=\"M4 20V4M4 20h16M8 16v-4M12 16V8M16 16v-6\"/>"},
  {"/meters", "Настройки", "<path d=\"M4 7h9M17 7h3M4 17h3M11 17h9\"/><circle cx=\"15\" cy=\"7\" r=\"2\"/><circle cx=\"9\" cy=\"17\" r=\"2\"/>"},
};

static const char SVT_PAGE_MAIN_BODY[] = R"rawliteral(<h1>Monitor Elehant</h1>
<div class="card msg err" id="err" hidden>Нет связи с прибором. Показаны последние полученные данные.</div>
<div id="list"><p class="mut">Загрузка...</p></div>
<p class="mut" id="info"></p>
<script>
const $=i=>document.getElementById(i);
const TN={1:'Газ',2:'Вода',4:'Тепло'};
const ST={'OK':'Норма','LOW BAT':'Батарея','NO DATA':'Нет данных','MEMORY':'Из памяти','WEAK BLE':'Слабый сигнал'};
function age(s){if(s<60)return s+' с';if(s<3600)return Math.floor(s/60)+' мин';if(s<86400)return Math.floor(s/3600)+' ч';return Math.floor(s/86400)+' д';}
function el(t,c,x){const e=document.createElement(t);if(c)e.className=c;if(x!==undefined)e.textContent=x;return e;}
function val(c,name,x,m){const d=el('div','val '+c,name),b=el('b','',x===null?'—':x.toFixed(m.dec));
 if(x!==null)b.append(el('small','',m.unit=='GJ'?' ГДж':' м³'));d.append(b);return d;}
function bat(p){const d=el('b',p<=20?'l2':p<=40?'l1':'l0'),s=el('div','bat'),i=el('i');i.style.width=Math.min(100,p)+'%';s.append(i);d.append(s,p+' %');return d;}
function card(m){
 const c=el('div','card'),h=el('div','top'),n=el('div'),v=el('div','two'),f=el('div','facts'),w=m.type==2;
 n.append(el('b','',TN[m.type]||m.type),el('span','mut',' № '+m.sn));
 h.append(n,el('span','pill l'+m.lv,ST[m.st]||m.st));
 if(m.two)v.append(val('c0','Общий',m.total,m),val('c1',m.n1||(w?'Горячая':'Тариф 1'),m.t1,m),val('c2 line',m.n2||(w?'Холодная':'Тариф 2'),m.t2,m));
 else v.append(val('c0 line',m.n1||'Показания',m.t1,m));
 [['Батарея',bat(m.bat)],['Температура',m.temp===null?'—':m.temp+' °C'],['Получено',age(m.age)+' назад'],['Сигнал',m.rssi+' dBm'],['Качество',m.q<0?'—':m.q+' %']]
 .forEach(x=>{const d=el('div');d.append(el('span','',x[0]),x[1]);f.append(d);});
 c.append(h,v,f);return c;}
async function load(){
 const a=new AbortController(),k=setTimeout(()=>a.abort(),8000);
 try{
  const d=await(await fetch('/api/meters',{signal:a.signal})).json();
  $('info').textContent='Версия '+d.ver+' · свободно ОЗУ '+Math.round(d.heap/1024)+' КБ (минимум '+Math.round(d.minheap/1024)+' КБ) · работает '+(d.up<3600?Math.floor(d.up/60)+' мин':age(d.up))+(d.sta?' · Wi-Fi '+d.sta:'');
  $('list').replaceChildren(...(d.meters.length?d.meters.map(card):[el('div','card','Счётчики не найдены, идёт поиск...')]));
  $('err').hidden=true;
 }catch(e){$('err').hidden=false;}
 clearTimeout(k);
}
// следующий запрос только после ответа на прошлый, при погашенном экране телефона плату не опрашиваем
(async function tick(){if(!document.hidden)await load();setTimeout(tick,5000);})();
document.addEventListener('visibilitychange',()=>{if(!document.hidden)load();});
</script>
)rawliteral";

class Svt15Web {
 public:
  Svt15Web() : server_(80) {}
  WebServer& server() { return server_; }   // для страницы обновления (monitor_ota.h)

  void begin(MeterManager* meters, WifiManager* wifi, TimeManager* clk, HistoryManager* hist, AlertManager* al, MeterCfgStore* store, TelegramManager* tg) {
    store_ = store;
    tg_ = tg;
    meters_ = meters;
    wifi_ = wifi;
    clk_ = clk;
    hist_ = hist;
    al_ = al;
    route("/", HTTP_ANY, [this]() { handleRoot(); });
    route("/api/meters", HTTP_ANY, [this]() { handleMeters(); });
    route("/api/ha", HTTP_ANY, [this]() { handleApiHa(); });
    route("/ha.yaml", HTTP_ANY, [this]() { handleHaYaml(); });
    route("/wifi", HTTP_ANY, [this]() { handleWifi(""); });
    route("/wifi/save", HTTP_POST, [this]() { handleWifiSave(); });
    route("/wifi/sta", HTTP_POST, [this]() { handleWifiSta(); });
    route("/wifi/name", HTTP_POST, [this]() { handleWifiName(); });
    route("/api/scan", HTTP_ANY, [this]() { handleScan(); });
    route("/ping", HTTP_ANY, [this]() { server_.send(200, "text/plain; charset=utf-8", "OK"); });
    route("/alarms", HTTP_ANY, [this]() { handleAlarmsPage(""); });
    route("/meters", HTTP_ANY, [this]() { handleMetersPage(); });
    route("/reset", HTTP_ANY, [this]() { handleResetPage(""); });
    route("/reset/do", HTTP_POST, [this]() { handleResetDo(); });
    route("/meter", HTTP_ANY, [this]() { handleMeterPage(""); });
    route("/meter/save", HTTP_POST, [this]() { handleMeterSave(); });
    route("/meter/now", HTTP_POST, [this]() { handleMeterNow(); });
    route("/telegram", HTTP_ANY, [this]() { handleTelegramPage(""); });
    route("/telegram/save", HTTP_POST, [this]() { handleTelegramSave(); });
    route("/telegram/check", HTTP_POST, [this]() { handleTelegramCheck(); });
    route("/telegram/test", HTTP_POST, [this]() { handleTelegramTest(); });
    route("/telegram/now", HTTP_POST, [this]() { handleTelegramNow(); });
    route("/telegram/detect", HTTP_POST, [this]() { handleTelegramDetect(); });
    route("/qrcode.js", HTTP_ANY, [this]() { handleQrJs(); });
    route("/alarms/ack", HTTP_POST, [this]() { handleAlarmAck(); });
    route("/alarms/remind", HTTP_POST, [this]() { handleRemindDismiss(); });
    route("/alarms/ackall", HTTP_POST, [this]() { al_->ackAllAlarms(); handleAlarmsPage("Все тревоги подтверждены."); });
    route("/alarms/suppress", HTTP_POST, [this]() { handleAlarmSuppress(); });
    route("/alarms/cfg", HTTP_POST, [this]() { handleAlarmCfg(); });
    route("/history", HTTP_ANY, [this]() { handleHistoryPage(); });
    route("/history/cfg", HTTP_POST, [this]() { handleHistoryCfg(); });
    route("/history.csv", HTTP_ANY, [this]() { handleCsv(); });
    route("/time", HTTP_ANY, [this]() { handleTimePage(""); });
    route("/time/save", HTTP_POST, [this]() { handleTimeSave(); });
    route("/time/ntp", HTTP_POST, [this]() { handleTimeNtp(); });
    route("/api/time", HTTP_ANY, [this]() {
      if (server_.method() == HTTP_POST) handleApiTimePost();
      else handleApiTimeGet();
    });
    route("/memory", HTTP_ANY, [this]() { handleMemoryPage(""); });
    route("/memory/days", HTTP_POST, [this]() { handleMemoryDays(); });
    route("/memory/clean", HTTP_POST, [this]() { handleMemoryClean(); });
#if SVT_FAKE_INTERNET
    // Проверки связи телефонов и компьютеров: ответ "интернет есть"
    route("/generate_204", HTTP_ANY, [this]() { server_.send(204, "text/plain", ""); });   // Android, Chrome
    route("/gen_204", HTTP_ANY, [this]() { server_.send(204, "text/plain", ""); });
    route("/hotspot-detect.html", HTTP_ANY, [this]() {                                     // iPhone, Mac
      server_.send(200, "text/html", "<HTML><HEAD><TITLE>Success</TITLE></HEAD><BODY>Success</BODY></HTML>");
    });
    route("/library/test/success.html", HTTP_ANY, [this]() {
      server_.send(200, "text/html", "<HTML><HEAD><TITLE>Success</TITLE></HEAD><BODY>Success</BODY></HTML>");
    });
    route("/connecttest.txt", HTTP_ANY, [this]() { server_.send(200, "text/plain", "Microsoft Connect Test"); });   // Windows
    route("/ncsi.txt", HTTP_ANY, [this]() { server_.send(200, "text/plain", "Microsoft NCSI"); });
    route("/success.txt", HTTP_ANY, [this]() { server_.send(200, "text/plain", "success\n"); });                     // Firefox
#endif
    server_.onNotFound([this]() {
      logReq();
      server_.send(404, "text/plain; charset=utf-8", "Not found");
    });
    server_.begin();
    SVT_SERIAL.println("WEB: started on port 80");
  }

  // Вызывать из loop()
  void loop() {
    server_.handleClient();
    if (resetPending_ && (int32_t)(millis() - resetAt_) >= 0) SVT_RESTART();
    if (restartAp_ && millis() - restartAt_ > 1500) {   // дать ответу уйти клиенту
      restartAp_ = false;
      wifi_->startAp();
    }
    if (applySta_ && millis() - applyStaAt_ > 1500) {
      applySta_ = false;
      wifi_->connectSta();
    }
    if (!applySta_) wifi_->loop();   // пока ответ не ушёл клиенту, попытки не начинаем
  }

 private:
  static String esc(const String& s) {
    String o;
    for (size_t i = 0; i < s.length(); i++) {
      char c = s[i];
      if (c == '&') o += "&amp;";
      else if (c == '<') o += "&lt;";
      else if (c == '>') o += "&gt;";
      else if (c == '"') o += "&quot;";
      else o += c;
    }
    return o;
  }

  static String jsonEsc(const String& s) {
    String o;
    for (size_t i = 0; i < s.length(); i++) {
      char c = s[i];
      if (c == '"' || c == '\\') { o += '\\'; o += c; }
      else if ((uint8_t)c >= 0x20) o += c;
    }
    return o;
  }

  // Регистрация обработчика с записью запроса в Serial0
  void route(const char* uri, HTTPMethod method, std::function<void()> fn) {
    server_.on(uri, method, [this, fn]() {
      logReq();
      fn();
    });
  }

  // Запись запроса в Serial0: видно, доходят ли запросы до платы
  void logReq() {
    if (SVT_WEB_LOG == 0) return;
    String u = server_.uri();
    if (SVT_WEB_LOG < 2 && u == "/api/meters") return;   // не засорять опросом страницы
    SVT_SERIAL.printf("WEB: %s %s from %s\n", server_.method() == HTTP_POST ? "POST" : "GET",
                      u.c_str(), server_.client().remoteIP().toString().c_str());
  }

  // ---------- отдача страниц: через буфер out_, без больших String ----------
  // Ответ уходит кусками по 1 КБ, каждый одной записью вместе со служебными строками HTTP:
  // стек сети держит отправленное в памяти, пока телефон не подтвердит приём, и мелкие записи
  // занимают там намного больше своего размера.
  #define SVT_WEB_MIN_HEAP 36000     // меньше свободно: ждём, пока телефон примет отправленное
  #define SVT_WEB_MAX_WAIT 1000      // но не дольше стольких миллисекунд на один ответ
  void flushOut() {
    if (!outLen_) return;            // пустой кусок завершил бы HTTP-ответ
    while (ESP.getFreeHeap() < SVT_WEB_MIN_HEAP && waited_ < SVT_WEB_MAX_WAIT && server_.client().connected()) {
      delay(5);
      waited_ += 5;
    }
    if (server_.version() == "HTTP/1.0") {   // старый клиент: служебных строк у кусков нет
      server_.client().write(out_ + OUT_HEAD, outLen_);
    } else {
      char h[OUT_HEAD + 1];
      snprintf(h, sizeof(h), "%04x\r\n", (unsigned)outLen_);
      memcpy(out_, h, OUT_HEAD);
      memcpy(out_ + OUT_HEAD + outLen_, "\r\n", 2);
      server_.client().write(out_, OUT_HEAD + outLen_ + 2);
    }
    outLen_ = 0;
  }
  void endOut() {
    flushOut();
    server_.sendContent("", 0);
    waited_ = 0;
  }
  void put(const char* s, size_t n) {
    while (n) {
      size_t k = OUT_SIZE - outLen_;
      if (k > n) k = n;
      memcpy(out_ + OUT_HEAD + outLen_, s, k);
      outLen_ += k;
      s += k;
      n -= k;
      if (outLen_ == OUT_SIZE) flushOut();
    }
  }
  void put(const char* s) { put(s, strlen(s)); }
  void put(const String& s) { put(s.c_str(), s.length()); }
  void putf(const char* fmt, ...) __attribute__((format(printf, 2, 3))) {
    char b[600];
    va_list a;
    va_start(a, fmt);
    int n = vsnprintf(b, sizeof(b), fmt, a);
    va_end(a);
    if (n >= (int)sizeof(b)) SVT_SERIAL.println("WEB: putf cut");   // строка не поместилась: видно в журнале
    put(b);
  }

  void pageHead(SvtTab tab, const char* title = nullptr, const char* msg = nullptr, bool sub = false, bool wide = false) {
    server_.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server_.send(200, "text/html; charset=utf-8", "");
    put(SVT_PAGE_MAIN);
    put(SVT_PAGE_STYLE);
    put("</head><body><nav>");
    for (uint8_t i = 0; i < TAB_COUNT; i++) {
      putf("<a href=\"%s\"%s><svg class=\"i\" viewBox=\"0 0 24 24\" aria-hidden=\"true\">", SVT_NAV[i].url,
           i == tab ? " class=\"on\" aria-current=\"page\"" : "");
      put(SVT_NAV[i].icon);
      put("</svg>");
      put(SVT_NAV[i].name);
      put("</a>");
    }
    put(wide ? "</nav><main class=\"wide\">" : "</nav><main>");
    if (sub) put("<a class=\"back\" href=\"/meters\">‹ Настройки</a>");
    if (title) { put("<h1>"); put(title); put("</h1>"); }
    if (msg && msg[0]) {
      bool err = strncmp(msg, "Ошибка", strlen("Ошибка")) == 0 || strncmp(msg, "Не ", strlen("Не ")) == 0;
      put(err ? "<div class=\"card msg err\" role=\"alert\">" : "<div class=\"card msg\" role=\"status\">");
      put(esc(String(msg)));
      put("</div>");
    }
  }

  // url: адрес самой страницы. После отправки формы он встаёт в строку браузера,
  // чтобы обновление страницы не отправило форму второй раз.
  void pageFoot(const char* url = nullptr) {
    put("</main><script>");
    if (url && server_.method() == HTTP_POST) { put("history.replaceState(null,'','"); put(url); put("');"); }
    put(SVT_FORM_JS SVT_SYNC_JS "</script></body></html>");
    endOut();
  }

  // Части форм
  void putCheck(const char* name, const char* label, bool on) {
    putf("<label class=\"ck\"><input type=\"checkbox\" name=\"%s\" value=\"1\"%s>", name, on ? " checked" : "");
    put(label);
    put("</label>");
  }
  void putNum(const char* name, const char* label, long lo, long hi, long v) {
    put("<label class=\"num\">");
    put(label);
    // у телефонной цифровой клавиатуры может не быть минуса: для таких полей оставляем обычную
    putf("<input name=\"%s\" type=\"number\"%s min=\"%ld\" max=\"%ld\" value=\"%ld\" required></label>", name,
         lo < 0 ? "" : " inputmode=\"numeric\"", lo, hi, v);
  }
  void putMeterIds(uint8_t type, uint32_t sn) {
    putf("<input type=\"hidden\" name=\"t\" value=\"%u\"><input type=\"hidden\" name=\"sn\" value=\"%lu\">",
         (unsigned)type, (unsigned long)sn);
  }
  void putKv(const char* k, const String& v) {
    put("<div class=\"kv\"><span>"); put(k); put("</span><b>"); put(esc(v)); put("</b></div>");
  }

  static const char* typeRu(uint8_t t) { return t == 1 ? "Газ" : (t == 4 ? "Тепло" : "Вода"); }
  // Название тарифа как на экране прибора: у воды горячая и холодная
  const char* tariffRu(const MeterData& m, uint8_t which) {
    const char* c = store_->customName(m.type, m.id, which);
    if (c[0]) return c;
    if (!m.twoTariff) return "Показания";
    if (m.type == 2) return which == 1 ? "Горячая" : "Холодная";
    return which == 1 ? "Тариф 1" : "Тариф 2";
  }

  void handleRoot() {
    pageHead(TAB_METERS);
    put(SVT_PAGE_MAIN_BODY);
    pageFoot();
  }

  void handleMeters() {
    server_.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server_.send(200, "application/json; charset=utf-8", "");
    char buf[420];
    String sta = wifi_->staConnected() ? wifi_->staIp() : String("");
    snprintf(buf, sizeof(buf), "{\"ver\":\"%s\",\"heap\":%u,\"minheap\":%u,\"up\":%lu,\"sta\":\"%s\",\"meters\":[",
             SVT15_LCD_VERSION, (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMinFreeHeap(),
             (unsigned long)(millis() / 1000UL),
             sta.c_str());
    put(buf);
    uint8_t n = meters_->count();
    bool first = true;
    for (uint8_t i = 0; i < n; i++) {
      MeterData m;
      if (!meters_->get(i, m)) continue;
      char t1[24], t2[24], total[24], tp[16];
      if (m.hasT1) snprintf(t1, sizeof(t1), "%.*f", m.dec, m.t1); else strcpy(t1, "null");
      if (m.twoTariff && m.hasT2) snprintf(t2, sizeof(t2), "%.*f", m.dec, m.t2); else strcpy(t2, "null");
       if (m.twoTariff && m.hasT1 && m.hasT2) snprintf(total, sizeof(total), "%.*f", m.dec, m.t1 + m.t2); else strcpy(total, "null");
      if (m.hasTemp) snprintf(tp, sizeof(tp), "%.1f", m.temp); else strcpy(tp, "null");
      Svt15Level lvl;
      const char* st = svt15Status(m, &lvl);
      snprintf(buf, sizeof(buf),
               "%s{\"type\":%u,\"sn\":%lu,\"model\":%u,\"two\":%s,\"unit\":\"%s\","
               "\"t1\":%s,\"t2\":%s,\"total\":%s,\"temp\":%s,\"bat\":%u,\"fw\":%.1f,\"rssi\":%d,"
               "\"age\":%lu,\"q\":%d,\"st\":\"%s\",\"lv\":%d,\"dec\":%u,",
               first ? "" : ",", m.type, (unsigned long)m.id, m.model,
               m.twoTariff ? "true" : "false", svt15Unit(m.type), t1, t2, total, tp,
               m.battery, m.fw, m.rssi,
               (unsigned long)(svt15AgeMs(m, millis()) / 1000UL), svt15Quality(m), st, (int)lvl, (unsigned)m.dec);
      put(buf);
      // названия тарифов, заданные пользователем (пусто: страница подставит своё)
      String nm = String("\"n1\":\"") + jsonEsc(String(store_->customName(m.type, m.id, 1))) + "\",\"n2\":\"" +
                  jsonEsc(String(store_->customName(m.type, m.id, 2))) + "\"}";
      put(nm);
      first = false;
    }
    put("]}");
    endOut();
  }

  void handleWifi(const char* msg) {
    pageHead(TAB_SETTINGS, "Wi-Fi", msg, true);

    // ---- домашний Wi-Fi ----
    put("<div class=\"card\"><h2>Домашняя сеть</h2>");
    if (!wifi_->staEnabled() || wifi_->staSsid().length() == 0) {
      putKv("Состояние", wifi_->staSsid().length() > 0 ? "отключена" : "не настроена");
    } else if (wifi_->staConnected()) {
      putKv("Подключено к", wifi_->staSsid());
      putKv("Адрес прибора", wifi_->staIp());
      putKv("Сигнал", String(wifi_->staRssi()) + " dBm");
    } else {
      putKv("Нет связи с", wifi_->staSsid());
      putKv("Причина", wifi_->staReasonText());
    }
    put("<button type=\"button\" class=\"sec\" id=\"scan\">Найти сети</button><div class=\"mut\" id=\"scanst\" role=\"status\"></div>"
        "<div class=\"nets\" id=\"nets\"></div><form method=\"POST\" action=\"/wifi/sta\">"
        "<label for=\"ssid\">Название сети</label><input id=\"ssid\" name=\"ssid\" maxlength=\"32\" autocomplete=\"off\" autocapitalize=\"none\" spellcheck=\"false\" value=\"");
    put(esc(wifi_->staSsid()));
    put("\"><label for=\"pw\">Пароль</label>"
        "<input id=\"pw\" name=\"pass\" type=\"password\" maxlength=\"63\" autocomplete=\"new-password\" autocapitalize=\"none\" spellcheck=\"false\">"
        "<p class=\"mut\">Для той же сети оставьте пустым, пароль не изменится.</p>"
        "<label class=\"ck\"><input type=\"checkbox\" id=\"see\">Показать пароль</label>");
    putCheck("en", "Подключаться к этой сети", wifi_->staEnabled() || wifi_->staSsid().length() == 0);   // при первой настройке уже включено
    put("<button type=\"submit\">Сохранить</button></form>"
        "<p class=\"mut\">Подходят только сети 2,4 ГГц.</p></div>");

    // ---- имя в сети ----
    String host = wifi_->hostName();
    put("<div class=\"card\"><h2>Адрес прибора</h2><p>");
    if (wifi_->mdnsOn()) {
      put("<a href=\"http://"); put(host); put(".local/\">"); put(host); put(".local</a>");
    } else put("Имя в сети не работает, открывайте прибор по IP.");
    put("</p><form method=\"POST\" action=\"/wifi/name\"><label for=\"hn\">Дописать к имени</label>"
        "<input id=\"hn\" name=\"part\" autocomplete=\"off\" autocapitalize=\"none\" spellcheck=\"false\" placeholder=\"Пусто: " SVT_MDNS_NAME ".local\" ");
    putf("maxlength=\"%d\" value=\"", (int)SVT_MDNS_PART_MAX);
    put(wifi_->hostPart());
    put("\"><p class=\"mut\" id=\"hp\">Латинские буквы, цифры и дефис. Например, kuhnya: " SVT_MDNS_NAME "-kuhnya.local</p>"
        "<button type=\"submit\">Сохранить</button></form>"
        "<p class=\"mut\">Имя работает в домашней сети и в сети прибора. Если телефон его не находит, откройте прибор по IP.</p></div>");

    // ---- точка доступа ----
    put("<div class=\"card\"><h2>Сеть прибора</h2>");
    putKv("Состояние", wifi_->apOn() ? "включена" : "выключена");
    if (wifi_->apOn()) putKv("Адрес", wifi_->apIp());
#if SVT_AP_OFF_MIN > 0
    putf("<p class=\"mut\">Выключается через %d мин после подключения к домашней сети. "
         "Если домашняя сеть пропала, включается снова через минуту.</p>", (int)SVT_AP_OFF_MIN);
#endif
    put("<form method=\"POST\" action=\"/wifi/save\"><label for=\"as\">Название сети</label>"
        "<input id=\"as\" name=\"ssid\" maxlength=\"32\" autocomplete=\"off\" autocapitalize=\"none\" spellcheck=\"false\" required value=\"");
    put(esc(wifi_->apSsid()));
    put("\"><label for=\"ap\">Пароль, от 8 символов</label>"
        "<input id=\"ap\" name=\"pass\" minlength=\"8\" maxlength=\"63\" autocomplete=\"off\" autocapitalize=\"none\" spellcheck=\"false\" required value=\"");
    put(esc(wifi_->apPass()));
    put("\"><button type=\"submit\">Сохранить</button></form>"
        "<p class=\"mut\">После сохранения сеть прибора перезапустится, подключитесь к ней заново.</p></div>");

    put(R"wifi(<script>
const $=i=>document.getElementById(i),b=$('scan'),st=$('scanst');
$('see').onchange=e=>{$('pw').type=e.target.checked?'text':'password';};
b.onclick=async()=>{b.disabled=true;st.textContent='Поиск...';$('nets').replaceChildren();
 for(let i=0;i<12;i++){
  try{const d=await(await fetch('/api/scan')).json();
   if(d.state=='done'){
    const seen=new Set(),l=d.nets.sort((x,y)=>y.r-x.r).filter(n=>!seen.has(n.s)&&seen.add(n.s));
    l.forEach(n=>{const o=document.createElement('button'),s=document.createElement('span');o.type='button';o.className='sec';
     o.textContent=n.s;s.className='mut';s.textContent=n.r+' dBm';o.append(s);
     o.onclick=()=>{$('ssid').value=n.s;$('pw').value='';$('nets').replaceChildren();st.textContent='';$('pw').focus();};$('nets').append(o);});
    st.textContent=l.length?'Выберите сеть:':'Сети не найдены';b.disabled=false;return;}
  }catch(e){}
  await new Promise(r=>setTimeout(r,1500));}
 st.textContent='Не удалось выполнить поиск';b.disabled=false;};
</script>)wifi");
    pageFoot("/wifi");
  }

  void handleWifiSave() {
    String ssid = server_.arg("ssid");
    String pass = server_.arg("pass");
    if (ssid.length() < 1 || ssid.length() > 32 || pass.length() < 8 || pass.length() > 63) {
      handleWifi("Ошибка: SSID 1-32 символа, пароль 8-63 символа. Параметры не изменены.");
      return;
    }
    wifi_->saveAp(ssid, pass);
    restartAp_ = true;
    restartAt_ = millis();
    handleWifi("Сохранено. Точка доступа перезапускается.");
  }

  void handleWifiName() {
    String part = server_.arg("part");
    if (!WifiManager::normHostPart(part)) {
      handleWifi("Ошибка: в имени до 20 латинских букв, цифр и дефисов, дефис не в начале и не в конце. Имя не изменено.");
      return;
    }
    bool ok = wifi_->saveHostPart(part);
    String m = ok ? "Сохранено. Новый адрес: http://" : "Ошибка: имя сохранено, но не включилось. Открывайте прибор по IP.";
    if (ok) { m += wifi_->hostName(); m += ".local"; }
    handleWifi(m.c_str());
  }

  void handleWifiSta() {
    String ssid = server_.arg("ssid");
    String pass = server_.arg("pass");
    bool en = server_.arg("en").length() > 0;
    if (ssid.length() > 32 || (en && ssid.length() == 0) ||
        (pass.length() > 0 && (pass.length() < 8 || pass.length() > 63))) {
      handleWifi("Ошибка: SSID до 32 символов, пароль 8-63 символа. Параметры не изменены.");
      return;
    }
    if (pass.length() == 0 && ssid == wifi_->staSsid()) pass = wifi_->staPass();   // та же сеть: пароль не менять
    wifi_->saveSta(ssid, pass, en);
    applySta_ = true;
    applyStaAt_ = millis();
    handleWifi(en ? "Сохранено. Идёт подключение к домашней сети." : "Сохранено. Домашний Wi-Fi отключён.");
  }

  // Асинхронный поиск сетей: повторять запрос, пока state не станет done
  void handleScan() {
    int n = WiFi.scanComplete();
    server_.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server_.send(200, "application/json; charset=utf-8", "");
    if (n == WIFI_SCAN_FAILED) {
      WiFi.scanNetworks(true);
      put("{\"state\":\"run\"}");
    } else if (n == WIFI_SCAN_RUNNING) {
      put("{\"state\":\"run\"}");
    } else {
      put("{\"state\":\"done\",\"nets\":[");
      bool first = true;
      for (int i = 0; i < n; i++) {
        String s = WiFi.SSID(i);
        if (s.length() == 0) continue;
        String item = first ? "" : ",";
        item += "{\"s\":\"";
        item += jsonEsc(s);
        item += "\",\"r\":";
        item += String(WiFi.RSSI(i));
        item += "}";
        put(item);
        first = false;
      }
      put("]}");
      WiFi.scanDelete();
    }
    endOut();
  }

  static void tzLabel(int m, char* out, size_t n) {
    int a = m < 0 ? -m : m;
    snprintf(out, n, "%c%d:%02d", m < 0 ? '-' : '+', a / 60, a % 60);
  }

  static bool validDate(const String& s) {   // YYYY-MM-DD
    if (s.length() != 10 || s[4] != '-' || s[7] != '-') return false;
    for (int i = 0; i < 10; i++) {
      if (i != 4 && i != 7 && !(s[i] >= '0' && s[i] <= '9')) return false;
    }
    return true;
  }

  // ---------- Время ----------
  void handleTimePage(const char* msg) {
    pageHead(TAB_SETTINGS, "Время", msg, true);
    char b[40];
    put("<div class=\"card\">");
    if (clk_->valid()) {
      char tz[12];
      TimeManager::fmtDateTime(clk_->local(), b, sizeof(b));
      tzLabel(clk_->tzMinutes(), tz, sizeof(tz));
      putKv("На приборе", b);
      putKv("Часовой пояс", String("UTC") + tz);
    } else {
      put("<p><b>Время не установлено.</b> Пока его нет, история не пишется.</p>");
    }
    put("<button type=\"button\" id=\"bs\">Взять время с телефона</button>"
        "<form method=\"POST\" action=\"/time/ntp\"><button type=\"submit\" class=\"sec\">Взять время из интернета</button></form></div>"
        "<form class=\"card\" method=\"POST\" action=\"/time/save\">"
        "<label for=\"tz\">Часовой пояс</label><select id=\"tz\" name=\"tz\">");
    for (int m = -720; m <= 840; m += 30) {
      char tz[12];
      tzLabel(m, tz, sizeof(tz));
      putf("<option value=\"%d\"%s>UTC%s</option>", m, sel(m == clk_->tzMinutes()), tz);
    }
    put("</select>");
    putCheck("ntp", "Брать время из интернета (NTP)", clk_->ntpEnabled());
    put("<label for=\"srv\">Сервер времени</label><input id=\"srv\" name=\"ntpsrv\" maxlength=\"60\" autocapitalize=\"none\" spellcheck=\"false\" value=\"");
    put(esc(clk_->ntpServer()));
    // Поле пустое: иначе сохранение пояса вернуло бы часы к минуте открытия страницы
    put("\"><label for=\"man\">Задать вручную, местное время</label>"
        "<input id=\"man\" type=\"datetime-local\" name=\"manual\">"
        "<p class=\"mut\">Оставьте пустым, чтобы не менять часы.</p>"
        "<button type=\"submit\">Сохранить</button></form>"
        "<p class=\"mut\">Перехода на летнее время нет. Своих часов на плате нет: после перезагрузки время берётся "
        "из интернета или с телефона, когда открыта эта страница.</p>"
        "<script>document.getElementById('bs').onclick=async()=>{"
        "const n=Math.floor(Date.now()/1000);"
        "await fetch('/api/time',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},"
        "body:'epoch='+n+'&tz='+(-new Date().getTimezoneOffset())+'&force=1'});location.href='/time';};</script>");
    pageFoot("/time");
  }

  void handleTimeSave() {
    int tz = server_.arg("tz").toInt();
    bool ntp = server_.arg("ntp").length() > 0;
    String srv = server_.arg("ntpsrv");
    srv.trim();
    String manual = server_.arg("manual");
    if (tz < -720 || tz > 840 || srv.length() > 60 || (ntp && srv.length() == 0)) {
      handleTimePage("Ошибка: проверьте часовой пояс и адрес NTP-сервера. Параметры не изменены.");
      return;
    }
    int64_t manualUtc = 0;
    bool haveManual = false;
    if (manual.length() >= 16) {   // YYYY-MM-DDTHH:MM
      int y = manual.substring(0, 4).toInt(), mo = manual.substring(5, 7).toInt();
      int d = manual.substring(8, 10).toInt(), hh = manual.substring(11, 13).toInt();
      int mi = manual.substring(14, 16).toInt();
      if (y < 2024 || y > 2100 || mo < 1 || mo > 12 || d < 1 || d > 31 || hh > 23 || mi > 59) {
        handleTimePage("Ошибка: неверная дата или время. Параметры не изменены.");
        return;
      }
      manualUtc = svtCivilToEpoch(y, mo, d, hh, mi) - (int64_t)tz * 60;
      haveManual = true;
    }
    clk_->setTz(tz, true);
    clk_->setNtp(ntp, srv);
    if (haveManual) clk_->setUtc((time_t)manualUtc);
    handleTimePage("Сохранено.");
  }

  void handleTimeNtp() {
    bool ok = clk_->syncNtpNow(wifi_->staConnected());
    handleTimePage(ok ? "Запрос времени по NTP отправлен, обновите страницу через несколько секунд."
                      : "Нет подключения к домашней сети, NTP недоступен.");
  }

  void handleApiTimeGet() {
    char b[160];
    snprintf(b, sizeof(b), "{\"valid\":%s,\"epoch\":%lu,\"tz\":%d,\"ntp\":%s}",
             clk_->valid() ? "true" : "false", (unsigned long)clk_->utc(), clk_->tzMinutes(),
             clk_->ntpEnabled() ? "true" : "false");
    server_.send(200, "application/json; charset=utf-8", b);
  }

  // Время из браузера: обновляется, если не установлено или расхождение больше 60 минут (force: кнопка)
  void handleApiTimePost() {
    long long epoch = atoll(server_.arg("epoch").c_str());
    int tz = server_.arg("tz").toInt();
    bool force = server_.arg("force").length() > 0;
    bool changed = false;
    if (epoch > 1700000000LL) changed = clk_->fromBrowser((time_t)epoch, tz, force);
    server_.send(200, "application/json; charset=utf-8", changed ? "{\"changed\":true}" : "{\"changed\":false}");
  }

  // ---------- Настройки счётчиков ----------
  bool findMeter(uint8_t type, uint32_t sn, uint8_t* idx) {
    uint8_t n = meters_->count();
    for (uint8_t i = 0; i < n; i++) {
      MeterData m;
      if (meters_->get(i, m) && m.type == type && m.id == sn) {
        if (idx) *idx = i;
        return true;
      }
    }
    return false;
  }

  static const char* sel(bool b) { return b ? " selected" : ""; }

  void handleMetersPage() {
    pageHead(TAB_SETTINGS, "Настройки");
    put("<h2>Счётчики</h2><div class=\"card list\">");
    uint8_t n = meters_->count();
    int rows = 0;
    for (uint8_t i = 0; i < n; i++) {
      MeterData m;
      if (!meters_->get(i, m)) continue;
      putf("<a href=\"/meter?t=%u&amp;sn=%lu\"><span>%s № %lu<span class=\"mut\">", (unsigned)m.type, (unsigned long)m.id,
           typeRu(m.type), (unsigned long)m.id);
      put(esc(String(tariffRu(m, 1))));
      if (m.twoTariff) { put(" и "); put(esc(String(tariffRu(m, 2)))); }
      put(store_->at(m.type, m.id).tgOn ? " · Telegram включён</span></span></a>" : " · Telegram выключен</span></span></a>");
      rows++;
    }
    if (rows == 0) put("<p>Счётчиков пока нет</p>");
    put("</div><h2>Прибор</h2><div class=\"card list\"><a href=\"/wifi\"><span>Wi-Fi<span class=\"mut\">");
    if (!wifi_->staEnabled() || wifi_->staSsid().length() == 0) put("Домашняя сеть не подключена");
    else {
      put(wifi_->staConnected() ? "Подключено к " : "Нет связи с ");
      put(esc(wifi_->staSsid()));
    }
    put("</span></span></a><a href=\"/telegram\"><span>Telegram<span class=\"mut\">");
    put(tg_->cfg.enabled ? "Отправка включена" : "Отправка выключена");
    put("</span></span></a><a href=\"/time\"><span>Время<span class=\"mut\">");
    if (clk_->valid()) {
      char dt[24];
      TimeManager::fmtDateTime(clk_->local(), dt, sizeof(dt));
      dt[16] = 0;
      put(dt);
    } else put("Не установлено");
    put("</span></span></a><a href=\"/memory\"><span>Память<span class=\"mut\">");
    if (hist_->ok()) putf("История хранится %u дн.", (unsigned)hist_->days());
    else put("Недоступна");
    put("</span></span></a><a href=\"/update\"><span>Обновление прошивки<span class=\"mut\">Версия " SVT15_LCD_VERSION "</span></span></a><a href=\"/reset\"><span>Сброс настроек</span></a></div>");
    pageFoot();
  }

  void handleMeterPage(const char* msg) {
    uint8_t type = (uint8_t)server_.arg("t").toInt();
    uint32_t sn = (uint32_t)server_.arg("sn").toInt();
    uint8_t idx = 0;
    MeterData m;
    if (!(type == 1 || type == 2 || type == 4) || sn == 0 || !findMeter(type, sn, &idx) || !meters_->get(idx, m)) {
      pageHead(TAB_SETTINGS, "Счётчик", msg, true);
      put("<div class=\"card\">Счётчик не найден. Откройте его со страницы «Настройки».</div>");
      pageFoot("/meters");
      return;
    }
    MeterCfg& c = store_->at(type, sn);
    char b[64];
    snprintf(b, sizeof(b), "%s № %lu", typeRu(type), (unsigned long)sn);
    pageHead(TAB_SETTINGS, b, msg, true);
    put("<form method=\"POST\" action=\"/meter/save\">");
    putMeterIds(type, sn);
    put("<div class=\"card\"><h2>Названия</h2>");
    for (uint8_t w = 1; w <= 2; w++) {
      const char* own = w == 1 ? c.name1 : c.name2;
      if (w == 2 && !m.twoTariff) {   // у однотарифного второго названия нет, но сохранённое не теряем
        put("<input type=\"hidden\" name=\"n2\" value=\""); put(esc(String(own))); put("\">");
        break;
      }
      const char* def = !m.twoTariff ? "Показания" : (type == 2 ? (w == 1 ? "Горячая" : "Холодная") : (w == 1 ? "Тариф 1" : "Тариф 2"));
      if (m.twoTariff) putf("<label for=\"n%u\">Тариф %u</label>", (unsigned)w, (unsigned)w);
      putf("<input id=\"n%u\" name=\"n%u\" maxlength=\"23\" aria-label=\"Название\" placeholder=\"%s\" value=\"", (unsigned)w, (unsigned)w, def);
      put(esc(String(own)));
      put("\">");
    }
    put("</div><div class=\"card\"><h2>Telegram</h2>");
    putCheck("en", "Отправлять этот счётчик", c.tgOn);
    put("<label for=\"mode\">Когда отправлять показания</label><select id=\"mode\" name=\"mode\">");
    static const char* const MODE[] = {"Не отправлять", "Каждый день", "Раз в неделю", "Раз в месяц"};
    for (uint8_t i = 0; i < 4; i++) putf("<option value=\"%u\"%s>%s</option>", (unsigned)i, sel(c.tgMode == i), MODE[i]);
    put("</select><div id=\"wd\"><label for=\"wds\">День недели</label><select id=\"wds\" name=\"day\">");
    static const char* const WD[] = {"Воскресенье", "Понедельник", "Вторник", "Среда", "Четверг", "Пятница", "Суббота"};
    for (uint8_t i = 1; i <= 7; i++) putf("<option value=\"%u\"%s>%s</option>", (unsigned)(i % 7), sel(c.tgDay == i % 7), WD[i % 7]);
    put("</select></div><div id=\"md\" style=\"margin-top:12px\">");
    putNum("day", "Число месяца, 1-28", 1, 28, c.tgDay >= 1 && c.tgDay <= 28 ? c.tgDay : 1);
    put("</div><div id=\"hr\" style=\"margin-top:12px\">");
    putNum("hour", "Час отправки, 0-23", 0, 23, c.tgHour);
    put("</div></div><div class=\"card\"><h2>Что отправлять</h2>");
    putCheck("f1", esc(String(tariffRu(m, 1))).c_str(), c.tgFields & SVT_TGF_T1);
    if (m.twoTariff) putCheck("f2", esc(String(tariffRu(m, 2))).c_str(), c.tgFields & SVT_TGF_T2);
    else if (c.tgFields & SVT_TGF_T2) put("<input type=\"hidden\" name=\"f2\" value=\"1\">");
    putCheck("ftemp", "Температура", c.tgFields & SVT_TGF_TEMP);
    putCheck("fbat", "Батарея", c.tgFields & SVT_TGF_BAT);
    putCheck("frssi", "Уровень сигнала", c.tgFields & SVT_TGF_RSSI);
    putCheck("ffw", "Версия прошивки счётчика", c.tgFields & SVT_TGF_FW);
    put("</div><div class=\"card\"><h2>Какие тревоги отправлять</h2>");
    for (uint8_t t = 0; t < AL_COUNT; t++) {
      snprintf(b, sizeof(b), "a%u", (unsigned)t);
      putCheck(b, SVT_ALARM_NAME[t], c.tgAlarms & (1u << t));
    }
    putNum("rep", "Повторять каждые, часов (0: один раз)", 0, 168, c.tgRepeatH);
    put("</div><button type=\"submit\">Сохранить</button></form>"
        "<form method=\"POST\" action=\"/meter/now\">");
    putMeterIds(type, sn);
    put("<button type=\"submit\" class=\"sec\">Отправить показания сейчас</button></form>");
    putf("<div class=\"card\" style=\"margin-top:20px\"><h2>Home Assistant</h2><p class=\"mut\">Файл настроек для этого счётчика с адресом прибора.</p>"
         "<a class=\"btn sec\" href=\"/ha.yaml?t=%u&amp;sn=%lu\">Скачать YAML</a></div>", (unsigned)type, (unsigned long)sn);
    // Показываем только нужное поле дня; скрытое поле отключено и не отправляется
    put("<script>(()=>{const $=i=>document.getElementById(i),m=$('mode'),f=()=>{"
        "[['wd',m.value==2],['md',m.value==3],['hr',m.value>0]].forEach(([i,on])=>{$(i).hidden=!on;"
        "if(i!='hr')$(i).querySelector('[name]').disabled=!on;});};m.onchange=f;f();})();</script>");
    snprintf(b, sizeof(b), "/meter?t=%u&sn=%lu", (unsigned)type, (unsigned long)sn);
    pageFoot(b);
  }

  void handleMeterSave() {
    uint8_t type = (uint8_t)server_.arg("t").toInt();
    uint32_t sn = (uint32_t)server_.arg("sn").toInt();
    if (!(type == 1 || type == 2 || type == 4) || sn == 0 || !findMeter(type, sn, nullptr)) {
      handleMeterPage("Ошибка: счётчик не найден.");
      return;
    }
    String n1 = server_.arg("n1"), n2 = server_.arg("n2");
    int mode = server_.arg("mode").toInt();
    int day = server_.arg("day").toInt(), hour = server_.arg("hour").toInt(), rep = server_.arg("rep").toInt();
    if (!MeterCfgStore::validName(n1.c_str()) || !MeterCfgStore::validName(n2.c_str())) {
      handleMeterPage("Ошибка: название тарифа до 23 символов, без кавычек, слэша и угловых скобок.");
      return;
    }
    if (mode < 0 || mode > 3 || hour < 0 || hour > 23 || rep < 0 || rep > 168) {
      handleMeterPage("Ошибка: проверьте расписание, час и повтор.");
      return;
    }
    if (mode == SVT_TGM_WEEKLY && (day < 0 || day > 6)) { handleMeterPage("Ошибка: день недели от 0 (вс) до 6 (сб)."); return; }
    if (mode == SVT_TGM_MONTHLY && (day < 1 || day > 28)) { handleMeterPage("Ошибка: число месяца от 1 до 28."); return; }
    if (mode != SVT_TGM_WEEKLY && mode != SVT_TGM_MONTHLY) day = 0;

    MeterCfg& c = store_->at(type, sn);
    snprintf(c.name1, sizeof(c.name1), "%s", n1.c_str());
    snprintf(c.name2, sizeof(c.name2), "%s", n2.c_str());
    c.tgOn = server_.arg("en").length() > 0;
    c.tgMode = (uint8_t)mode;
    c.tgDay = (uint8_t)day;
    c.tgHour = (uint8_t)hour;
    c.tgRepeatH = (uint8_t)rep;
    uint8_t f = 0;
    if (server_.arg("f1").length()) f |= SVT_TGF_T1;
    if (server_.arg("f2").length()) f |= SVT_TGF_T2;
    if (server_.arg("ftemp").length()) f |= SVT_TGF_TEMP;
    if (server_.arg("fbat").length()) f |= SVT_TGF_BAT;
    if (server_.arg("frssi").length()) f |= SVT_TGF_RSSI;
    if (server_.arg("ffw").length()) f |= SVT_TGF_FW;
    c.tgFields = f;
    uint8_t a = 0;
    for (uint8_t t = 0; t < AL_COUNT; t++) {
      char name[4];
      snprintf(name, sizeof(name), "a%u", (unsigned)t);
      if (server_.arg(name).length()) a |= (uint8_t)(1u << t);
    }
    c.tgAlarms = a;
    store_->save();
    handleMeterPage("Сохранено.");
  }

  void handleMeterNow() {
    uint8_t type = (uint8_t)server_.arg("t").toInt();
    uint32_t sn = (uint32_t)server_.arg("sn").toInt();
    uint8_t idx = 0;
    if (!findMeter(type, sn, &idx)) { handleMeterPage("Ошибка: счётчик не найден."); return; }
    handleMeterPage(tg_->sendMeterNow(idx) ? "Показания поставлены в очередь отправки."
                                           : "Не отправлено: Telegram выключен или не настроен, либо нет данных счётчика.");
  }

  // ---------- Telegram ----------

  void handleTelegramPage(const char* msg) {
    pageHead(TAB_SETTINGS, "Telegram", msg, true);
    put("<div class=\"card\">");
    putKv("Отправка", tg_->cfg.enabled ? "включена" : "выключена");
    putKv("Токен", tg_->cfg.token.length() ? String("...") + tg_->tokenTail() : String("не задан"));
    putKv("Бот", tg_->cfg.botName.length() ? String("@") + tg_->cfg.botName : String("не определён"));
    putKv("В очереди", String((int)tg_->queued()));
    String st = tgStatusRu(tg_->status());
    if (tg_->lastCode()) { st += ", код "; st += String(tg_->lastCode()); }
    putKv("Последняя отправка", st);
    put("</div><form class=\"card\" method=\"POST\" action=\"/telegram/save\">"
        "<label for=\"tk\">Токен бота от @BotFather</label>"
        "<input id=\"tk\" name=\"token\" type=\"password\" maxlength=\"90\" autocomplete=\"off\" placeholder=\"");
    put(tg_->cfg.token.length() ? "Пусто: не менять" : "123456:ABC...");
    put("\"><label for=\"ch\">ID чата или @имя канала</label>"
        "<input id=\"ch\" name=\"chat\" maxlength=\"40\" autocapitalize=\"none\" spellcheck=\"false\" autocomplete=\"off\" value=\"");
    put(esc(tg_->cfg.chat));
    put("\"><p class=\"mut\">ID группы начинается с минуса.</p>");
    putCheck("en", "Отправлять в Telegram", tg_->cfg.enabled);
    putCheck("alarms", "Отправлять тревоги", tg_->cfg.alarms);
    put("<button type=\"submit\">Сохранить</button></form>"
        "<div class=\"card\"><h2>Настройка и проверка</h2>"
        "<form method=\"POST\" action=\"/telegram/check\"><button type=\"submit\" class=\"sec\">Проверить токен</button></form>"
        "<form method=\"POST\" action=\"/telegram/detect\"><button type=\"submit\" class=\"sec\">Найти ID чата</button></form>"
        "<p class=\"mut\">Сначала отправьте боту любое сообщение.</p>"
        "<form method=\"POST\" action=\"/telegram/test\"><button type=\"submit\" class=\"sec\">Тестовое сообщение</button></form>"
        "<form method=\"POST\" action=\"/telegram/now\"><button type=\"submit\" class=\"sec\">Отправить показания сейчас</button></form></div>"
        "<div class=\"card\"><h2>Бот</h2>");
    String link;
    if (tg_->botLink(link)) {
      // QR строит браузер по ссылке (библиотека /qrcode.js). Ссылка содержит только буквы, цифры и _
      put("<a class=\"btn sec\" href=\""); put(link); put("\">Открыть бота</a><div id=\"qr\"></div>"
          "<script src=\"/qrcode.js\"></script><script>var q=qrcode(0,'M');q.addData('");
      put(link);
      put("');q.make();document.getElementById('qr').innerHTML=q.createSvgTag({cellSize:6,margin:4,scalable:true});</script>");
    } else {
      put("<p class=\"mut\">Нажмите «Проверить токен», тогда появятся ссылка и QR-код.</p>");
    }
    put("</div><p class=\"mut\">Токен хранится в памяти прибора и полностью не показывается. "
        "Проверка сертификата Telegram отключена, поэтому не пользуйтесь отправкой в чужих сетях.</p>");
    pageFoot("/telegram");
  }

  static String tgStatusRu(const char* s) {
    if (!strcmp(s, "idle")) return "ещё не было";
    if (!strcmp(s, "ok")) return "доставлено";
    if (!strcmp(s, "not configured")) return "не настроено";
    if (!strcmp(s, "no home Wi-Fi")) return "нет домашней сети";
    if (!strcmp(s, "low memory")) return "мало памяти";
    if (!strncmp(s, "error", 5)) return "ошибка";
    return s;
  }

  void handleTelegramSave() {
    String tok = server_.arg("token"), chat = server_.arg("chat");
    tok.trim();
    chat.trim();
    bool en = server_.arg("en").length() > 0, alarms = server_.arg("alarms").length() > 0;
    if (tok.length() && !TelegramManager::validToken(tok)) {
      handleTelegramPage("Ошибка: токен неверного вида (формат 123456:ABC...). Параметры не изменены.");
      return;
    }
    if (chat.length() && !TelegramManager::validChat(chat)) {
      handleTelegramPage("Ошибка: ID чата (число, для группы с минусом) или @имя. Параметры не изменены.");
      return;
    }
    // Токен сохраняется даже без ID чата: отправку тогда включить нельзя, пока нет ID и токена
    bool noChat = en && !(chat.length() || tg_->cfg.chat.length());
    bool noTok = en && !(tok.length() || TelegramManager::validToken(tg_->cfg.token));
    if (noChat || noTok) en = false;
    if (tok.length()) {
      if (tok != tg_->cfg.token) tg_->cfg.botName = "";
      tg_->cfg.token = tok;
    }
    if (chat.length()) tg_->cfg.chat = chat;
    tg_->cfg.enabled = en;
    tg_->cfg.alarms = alarms;
    tg_->save();
    handleTelegramPage(noChat ? "Токен сохранён. ID чата пока нет: определите его кнопкой и включите отправку."
                       : noTok ? "Сохранено. Отправка выключена: укажите токен бота."
                               : "Сохранено.");
  }

  // ---------- REST для Home Assistant: счётчики по серийному номеру, плоские поля ----------
  static const char* typeWord(uint8_t t) { return t == 1 ? "gas" : (t == 4 ? "heat" : "water"); }

  void handleApiHa() {
    server_.sendHeader("Cache-Control", "no-store");
    server_.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server_.send(200, "application/json; charset=utf-8", "");
    char b[160];
    snprintf(b, sizeof(b), "{\"ver\":\"%s\",\"time\":%lu,\"meters\":{", SVT15_LCD_VERSION,
             (unsigned long)(clk_->valid() ? clk_->utc() : 0));
    put(b);
    uint8_t n = meters_->count();
    bool first = true;
    for (uint8_t i = 0; i < n; i++) {
      MeterData m;
      if (!meters_->get(i, m)) continue;
      MeterCfg& c = store_->at(m.type, m.id);
      Svt15Level lvl;
      const char* st = svt15Status(m, &lvl);
      char t1[24], t2[24], total[24], tp[16], fw[12];
      if (m.hasT1) snprintf(t1, sizeof(t1), "%.*f", m.dec, m.t1); else strcpy(t1, "null");
      if (m.twoTariff && m.hasT2) snprintf(t2, sizeof(t2), "%.*f", m.dec, m.t2); else strcpy(t2, "null");
       if (m.twoTariff && m.hasT1 && m.hasT2) snprintf(total, sizeof(total), "%.*f", m.dec, m.t1 + m.t2); else strcpy(total, "null");
      if (m.hasTemp) snprintf(tp, sizeof(tp), "%.1f", m.temp); else strcpy(tp, "null");
      snprintf(fw, sizeof(fw), "%.1f", m.fw);
      int q = svt15Quality(m);
      String n1 = jsonEsc(String(store_->name(m.type, m.id, 1, m.twoTariff)));
      String n2 = jsonEsc(String(store_->name(m.type, m.id, 2, m.twoTariff)));
      char body[520];
      snprintf(body, sizeof(body),
               "%s\"%lu\":{\"type\":\"%s\",\"name1\":\"%s\",\"name2\":\"%s\",\"two\":%s,\"unit\":\"%s\","
               "\"t1\":%s,\"t2\":%s,\"total\":%s,\"temp\":%s,\"battery\":%u,\"rssi\":%d,\"quality\":%s,"
               "\"status\":\"%s\",\"age_s\":%lu,\"fw\":%s}",
               first ? "" : ",", (unsigned long)m.id, typeWord(m.type), n1.c_str(), n2.c_str(),
               m.twoTariff ? "true" : "false", svt15Unit(m.type), t1, t2, total, tp,
               (unsigned)m.battery, (int)m.rssi, q < 0 ? "null" : (String(q)).c_str(), st,
               (unsigned long)(svt15AgeMs(m, millis()) / 1000UL), fw);
      put(body);
      first = false;
    }
    put("}}");
    endOut();
  }

  // ---------- Файл для Home Assistant: генерирует плата (реальный IP и серийные номера) ----------
  void haSensor(const char* ip, uint32_t sn, const char* field, const char* label, const char* unit,
                const char* devClass, const char* stateClass, int interval) {
    char b[420];
    snprintf(b, sizeof(b),
             "  - platform: rest\n"
             "    name: \"%s\"\n"
             "    unique_id: svt15_%lu_%s\n"
             "    resource: http://%s/api/ha\n"
             "    scan_interval: %d\n"
             "    value_template: \"{{ value_json.meters['%lu'].%s }}\"\n",
             label, (unsigned long)sn, field, ip, interval, (unsigned long)sn, field);
    put(b);
    if (unit && unit[0]) { snprintf(b, sizeof(b), "    unit_of_measurement: \"%s\"\n", unit); put(b); }
    if (devClass && devClass[0]) { snprintf(b, sizeof(b), "    device_class: %s\n", devClass); put(b); }
    if (stateClass && stateClass[0]) { snprintf(b, sizeof(b), "    state_class: %s\n", stateClass); put(b); }
  }

  void handleHaYaml() {
    bool up = wifi_->staConnected();
    String ip = up ? wifi_->staIp() : String("192.168.4.1");
    // ?t=тип&sn=номер — файл только для одного счётчика; без параметров — для всех
    bool only = server_.arg("sn").length() > 0;
    uint8_t wantT = (uint8_t)server_.arg("t").toInt();
    uint32_t wantSn = (uint32_t)server_.arg("sn").toInt();
    auto want = [&](const MeterData& mm) { return !only || (mm.type == wantT && mm.id == wantSn); };
    uint8_t n = 0;
    for (uint8_t i = 0; i < meters_->count(); i++) {
      MeterData mm;
      if (meters_->get(i, mm) && want(mm)) n++;
    }
    server_.sendHeader("Cache-Control", "no-store");
    if (only) {
      char fn[48];
      snprintf(fn, sizeof(fn), "attachment; filename=svt15_%lu.yaml", (unsigned long)wantSn);
      server_.sendHeader("Content-Disposition", fn);
    }
    server_.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server_.send(200, "text/plain; charset=utf-8", "");
    char b[260];
    snprintf(b, sizeof(b), "# Файл для Home Assistant, создан платой Monitor Elehant %s\n# IP платы: %s\n", SVT15_LCD_VERSION, ip.c_str());
    put(b);
    if (!up) put("# ВНИМАНИЕ: плата не в домашней сети, адрес 192.168.4.1 из Home Assistant недоступен.\n# Подключите домашний Wi-Fi и скачайте файл снова.\n");
    if (n == 0) {
      put("sensor: []\nbinary_sensor: []\n");
      endOut();
      return;
    }
    put("sensor:\n");
    for (uint8_t i = 0; i < meters_->count(); i++) {
      MeterData m;
      if (!meters_->get(i, m) || !want(m)) continue;
      uint32_t sn = m.id;
      const char* tl = m.type == 1 ? "Газ" : (m.type == 4 ? "Тепло" : "Вода");
      const char* u = m.type == 4 ? "GJ" : "m³";
      const char* dc = m.type == 2 ? "water" : (m.type == 1 ? "gas" : "");
      char lbl[96];
      snprintf(lbl, sizeof(lbl), "%s %lu %s", tl, (unsigned long)sn, store_->name(m.type, sn, 1, m.twoTariff));
      haSensor(ip.c_str(), sn, "t1", lbl, u, dc, "total_increasing", 60);
      if (m.twoTariff) {
        snprintf(lbl, sizeof(lbl), "%s %lu %s", tl, (unsigned long)sn, store_->name(m.type, sn, 2, true));
        haSensor(ip.c_str(), sn, "t2", lbl, u, dc, "total_increasing", 60);
         snprintf(lbl, sizeof(lbl), "%s %lu ОБ", tl, (unsigned long)sn);
         haSensor(ip.c_str(), sn, "total", lbl, u, dc, "total_increasing", 60);
      }
      if (m.hasTemp) {
        snprintf(lbl, sizeof(lbl), "%s %lu температура", tl, (unsigned long)sn);
        haSensor(ip.c_str(), sn, "temp", lbl, "°C", "temperature", "measurement", 300);
      }
      snprintf(lbl, sizeof(lbl), "%s %lu батарея", tl, (unsigned long)sn);
      haSensor(ip.c_str(), sn, "battery", lbl, "%", "battery", "measurement", 300);
      snprintf(lbl, sizeof(lbl), "%s %lu сигнал", tl, (unsigned long)sn);
      haSensor(ip.c_str(), sn, "rssi", lbl, "dBm", "signal_strength", "measurement", 300);
      snprintf(lbl, sizeof(lbl), "%s %lu статус", tl, (unsigned long)sn);
      haSensor(ip.c_str(), sn, "status", lbl, "", "", "", 60);
      snprintf(lbl, sizeof(lbl), "%s %lu данные, с", tl, (unsigned long)sn);
      haSensor(ip.c_str(), sn, "age_s", lbl, "s", "", "measurement", 60);
    }
    put("binary_sensor:\n");
    for (uint8_t i = 0; i < meters_->count(); i++) {
      MeterData m;
      if (!meters_->get(i, m) || !want(m)) continue;
      const char* tl = m.type == 1 ? "Газ" : (m.type == 4 ? "Тепло" : "Вода");
      char b2[360];
      snprintf(b2, sizeof(b2),
               "  - platform: rest\n"
               "    name: \"%s %lu проблема\"\n"
               "    unique_id: svt15_%lu_problem\n"
               "    resource: http://%s/api/ha\n"
               "    scan_interval: 60\n"
               "    value_template: \"{{ value_json.meters['%lu'].status != 'OK' }}\"\n"
               "    device_class: problem\n",
               tl, (unsigned long)m.id, (unsigned long)m.id, ip.c_str(), (unsigned long)m.id);
      put(b2);
    }
    endOut();
  }

  // ---------- Сброс настроек ----------
  void handleResetPage(const char* msg) {
    pageHead(TAB_SETTINGS, "Сброс настроек", msg, true);
    put("<form class=\"card\" method=\"POST\" action=\"/reset/do\">"
        "<label class=\"ck\"><input type=\"radio\" name=\"mode\" value=\"settings\" checked>Только настройки</label>"
        "<p class=\"mut\">Wi-Fi, время, тревоги и напоминания, Telegram, названия тарифов, срок хранения истории. "
        "Сеть прибора вернётся к заводскому названию и паролю.</p>"
        "<label class=\"ck\"><input type=\"radio\" name=\"mode\" value=\"full\">Полный сброс</label>"
        "<p class=\"mut\">То же и ещё список счётчиков и вся история.</p>"
        "<label for=\"cf\">Для подтверждения введите RESET</label>"
        "<input id=\"cf\" name=\"confirm\" autocomplete=\"off\" autocapitalize=\"characters\" spellcheck=\"false\">"
        "<button type=\"submit\" class=\"red\">Сбросить</button>"
        "<p class=\"mut\">Прибор перезагрузится через 2 секунды.</p></form>");
    pageFoot("/reset");
  }

  void handleResetDo() {
    if (server_.arg("confirm") != "RESET") {
      handleResetPage("Не сброшено: введите RESET в поле подтверждения.");
      return;
    }
    bool full = server_.arg("mode") == "full";
    static const char* const settingsNs[] = {"svt15wifi", "svt15time", "svt15alm", "svt15hist", "svt15tg", "svt15mcfg"};
    for (const char* ns : settingsNs) {
      Preferences p;
      if (p.begin(ns, false)) { p.clear(); p.end(); }
    }
    if (full) {
      Preferences p;
      if (p.begin("svt15", false)) { p.clear(); p.end(); }
      if (LittleFS.exists(SVT_HIST_FILE)) LittleFS.remove(SVT_HIST_FILE);
    }
    SVT_SERIAL.println(full ? "WEB RESET: full" : "WEB RESET: settings");
    resetPending_ = true;
    resetAt_ = millis() + 2000UL;
    handleResetPage(full ? "Полный сброс выполнен. Плата перезагрузится через 2 секунды."
                         : "Настройки сброшены. Плата перезагрузится через 2 секунды.");
  }

  // Библиотека QR для браузера (файл из прошивки)
  void handleQrJs() {
    server_.sendHeader("Cache-Control", "max-age=86400");
    server_.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server_.send(200, "application/javascript; charset=utf-8", "");
    put(SVT_QRJS, sizeof(SVT_QRJS) - 1);
    endOut();
  }

  void handleTelegramDetect() {
    String r;
    tg_->detectChat(r);
    handleTelegramPage(r.c_str());
  }

  void handleTelegramCheck() {
    String r;
    tg_->checkToken(r);
    handleTelegramPage(r.c_str());
  }

  void handleTelegramTest() {
    handleTelegramPage(tg_->sendTest() ? "Тестовое сообщение поставлено в очередь."
                                       : "Не отправлено: Telegram выключен или не настроен.");
  }

  void handleTelegramNow() {
    tg_->sendAllNow();
    handleTelegramPage("Показания всех счётчиков с включённой отправкой поставлены в очередь.");
  }

  // QR в виде монохромного BMP, собранного на плате без библиотек (модуль 6 точек, тихая зона 4 модуля)
  // ---------- Тревоги и напоминания ----------
  // Причина приходит в виде для LCD без кириллицы ("111h>72h"), на странице пишем по-русски
  void putReason(const char* r) {
    String o;
    for (; *r; r++) {
      if (r[0] == '<' && r[1] == '=') { o += " ≤ "; r++; }
      else if (r[0] == '>' && r[1] == '=') { o += " ≥ "; r++; }
      else if (*r == '<' || *r == '>') { o += *r == '<' ? " &lt; " : " &gt; "; }
      else if (*r == 'h') o += " ч";
      else if (*r == 'L') o += " л";
      else if (*r == 'C') o += " °C";
      else if (*r == 'd') o += " d";        // dBm
      else o += *r;
    }
    put(o);
  }

  void handleAlarmsPage(const char* msg) {
    pageHead(TAB_ALARMS, "Тревоги", msg);
    char rs[24], nm[8];
    uint8_t mc = meters_->count();
    uint32_t now = millis();
    int rows = 0, fresh = 0;
    for (uint8_t i = 0; i < mc; i++) {
      MeterData m;
      if (!meters_->get(i, m)) continue;
      for (uint8_t t = 0; t < AL_COUNT; t++) {
        const AlarmState& s = al_->state(i, t);
        if (!s.active) continue;
        al_->reasonText(i, t, rs, sizeof(rs));
        bool sup = al_->suppressed(t, now);
        putf("<div class=\"card\"><div class=\"top\"><b>%s</b><span class=\"pill%s\">%s</span></div>%s № %lu<br>",
             SVT_ALARM_NAME[t], s.acked || sup ? "" : " l2", s.acked ? "принята" : (sup ? "подавлена" : "новая"),
             typeRu(m.type), (unsigned long)m.id);
        putReason(rs);
        if (!s.acked) {
          putf("<form method=\"POST\" action=\"/alarms/ack\"><input type=\"hidden\" name=\"m\" value=\"%u\">"
               "<input type=\"hidden\" name=\"t\" value=\"%u\"><button type=\"submit\">Принять</button></form>", (unsigned)i, (unsigned)t);
          fresh++;
        }
        put("</div>");
        rows++;
      }
    }
    if (rows == 0) put("<div class=\"card l0\"><b>Активных тревог нет</b></div>");
    if (fresh > 1) put("<form method=\"POST\" action=\"/alarms/ackall\" style=\"margin-bottom:12px\"><button type=\"submit\" class=\"sec\">Принять все</button></form>");
    if (rows > 0) put("<p class=\"mut\">Принятая тревога остаётся в списке, пока не исчезнет причина. "
                      "На приборе любая кнопка принимает показанную тревогу, обе вместе принимают все.</p>");

    // ---- подавление ----
    for (uint8_t t = 0; t < AL_COUNT; t++) {
      uint32_t left = al_->suppressLeftMin(t);
      if (!al_->suppressed(t, now)) continue;
      putf("<form class=\"card\" method=\"POST\" action=\"/alarms/suppress\"><b>%s</b><div class=\"mut\">Подавлена, осталось %lu ч %lu мин</div>"
           "<input type=\"hidden\" name=\"t\" value=\"%u\"><button type=\"submit\" name=\"clear\" value=\"1\" class=\"sec\">Снять подавление</button></form>",
           SVT_ALARM_NAME[t], (unsigned long)(left / 60), (unsigned long)(left % 60), (unsigned)t);
    }
    put("<details><summary>Подавить тревогу</summary><form method=\"POST\" action=\"/alarms/suppress\">"
        "<label for=\"st\">Какую</label><select id=\"st\" name=\"t\">");
    for (uint8_t t = 0; t < AL_COUNT; t++) putf("<option value=\"%u\">%s</option>", (unsigned)t, SVT_ALARM_NAME[t]);
    put("</select><label for=\"hp\">На сколько</label><select id=\"hp\" name=\"hp\">"
        "<option value=\"1\">1 час</option><option value=\"3\">3 часа</option><option value=\"6\">6 часов</option>"
        "<option value=\"12\">12 часов</option><option value=\"24\">24 часа</option><option value=\"0\">Своё число часов</option></select>"
        "<div id=\"hc\" hidden><label for=\"hci\">Часов, 1-999</label><input id=\"hci\" name=\"hc\" type=\"number\" inputmode=\"numeric\" min=\"1\" max=\"999\"></div>"
        "<button type=\"submit\">Подавить</button></form>"
        "<p class=\"mut\">Подавленная тревога не показывается на экране прибора и не уходит в Telegram, но остаётся в списке. "
        "Перезагрузка снимает подавление.</p></details>"
        "<script>document.getElementById('hp').onchange=e=>{document.getElementById('hc').hidden=e.target.value!='0';};</script>");

    // ---- пороги ----
    const AlarmSettings& c = al_->cfg;
    put("<form method=\"POST\" action=\"/alarms/cfg\"><details><summary>Пороги тревог</summary>");
    for (uint8_t t = 0; t < AL_COUNT; t++) {
      snprintf(nm, sizeof(nm), "en%u", (unsigned)t);
      put("<div class=\"th\">");
      putCheck(nm, SVT_ALARM_NAME[t], c.mask & (1u << t));
      switch (t) {
        case AL_LOW_BAT:     putNum("lowbat", "Порог, %", 0, 100, c.lowBat); break;
        case AL_HIGH_TEMP:   putNum("temp", "Порог, °C", -20, 150, c.highTemp); break;
        case AL_NO_DATA:     putNum("nodata", "Через сколько часов", 1, 999, c.noDataH); break;
        case AL_NO_FLOW:     putNum("noflow", "Через сколько часов", 1, 999, c.noFlowH); break;
        case AL_DAILY_LIMIT: putNum("lim1", "Тариф 1, литров (0: нет)", 0, 100000, (long)c.limit1);
                             putNum("lim2", "Тариф 2, литров (0: нет)", 0, 100000, (long)c.limit2); break;
        case AL_WEAK_BLE:    putNum("weak", "Порог, dBm", -120, 0, c.weakDbm); break;
      }
      put("</div>");
    }
    put("<button type=\"submit\">Сохранить</button>"
        "<p class=\"mut\">Суточный лимит считается от первых показаний за сутки и работает при установленном времени. "
        "Расход отсчитывается от запуска прибора.</p></details>"
        "<details><summary>Напоминание о показаниях</summary>");
    putCheck("remen", "Напоминать каждый месяц", c.remEnabled);
    putNum("remday", "Число месяца, 1-28", 1, 28, c.remDay);
    putNum("remfrom", "С часа, 0-23", 0, 23, c.remFrom);
    putNum("remto", "До часа, 1-24", 1, 24, c.remTo);
    // кнопка относится к отдельной форме: пороги она не сохраняет
    put("<button type=\"submit\">Сохранить</button>"
        "<button type=\"submit\" form=\"rem\" class=\"sec\">Не напоминать в этом месяце</button></details></form>"
        "<form id=\"rem\" method=\"POST\" action=\"/alarms/remind\"></form>"
        // поле с ошибкой в свёрнутом блоке браузер показать не может: раскрываем блок
        "<script>document.addEventListener('invalid',e=>{const d=e.target.closest('details');if(d)d.open=true;},true);</script>");
    pageFoot("/alarms");
  }

  void handleRemindDismiss() {
    if (al_->dismissReminderThisMonth()) handleAlarmsPage("Напоминание подавлено на этот месяц.");
    else handleAlarmsPage("Не подавлено: сначала установите время (откройте страницу «Время» или включите NTP).");
  }

  void handleAlarmAck() {
    al_->ackAlarm((uint8_t)server_.arg("m").toInt(), (uint8_t)server_.arg("t").toInt());
    handleAlarmsPage("Тревога подтверждена.");
  }

  void handleAlarmSuppress() {
    int t = server_.arg("t").toInt();
    if (t < 0 || t >= AL_COUNT) {
      handleAlarmsPage("Ошибка: неизвестный тип тревоги.");
      return;
    }
    if (server_.arg("clear").length() > 0) {
      al_->suppress((uint8_t)t, 0);
      handleAlarmsPage("Подавление снято.");
      return;
    }
    int hp = server_.arg("hp").toInt();
    int hours = hp > 0 ? hp : (int)server_.arg("hc").toInt();
    if (hours < 1 || hours > 999) {
      handleAlarmsPage("Ошибка: число часов от 1 до 999.");
      return;
    }
    al_->suppress((uint8_t)t, (uint32_t)hours);
    handleAlarmsPage("Тревога подавлена.");
  }

  void handleAlarmCfg() {
    long lowbat = server_.arg("lowbat").toInt(), temp = server_.arg("temp").toInt();
    long nodata = server_.arg("nodata").toInt(), noflow = server_.arg("noflow").toInt();
    long lim1 = server_.arg("lim1").toInt(), lim2 = server_.arg("lim2").toInt();
    long weak = server_.arg("weak").toInt();
    long remday = server_.arg("remday").toInt(), remfrom = server_.arg("remfrom").toInt(), remto = server_.arg("remto").toInt();
    if (lowbat < 0 || lowbat > 100 || temp < -20 || temp > 150 || nodata < 1 || nodata > 999 ||
        noflow < 1 || noflow > 999 || lim1 < 0 || lim1 > 100000 || lim2 < 0 || lim2 > 100000 ||
        weak < -120 || weak > 0 || remday < 1 || remday > 28 || remfrom < 0 || remfrom > 23 ||
        remto < 1 || remto > 24) {
      handleAlarmsPage("Ошибка: значение вне допустимого диапазона. Параметры не изменены.");
      return;
    }
    AlarmSettings& c = al_->cfg;
    uint16_t mask = 0;
    for (uint8_t t = 0; t < AL_COUNT; t++) {
      char name[6];
      snprintf(name, sizeof(name), "en%u", t);
      if (server_.arg(name).length() > 0) mask |= (1u << t);
    }
    c.mask = mask;
    c.lowBat = (uint8_t)lowbat;
    c.highTemp = (int16_t)temp;
    c.noDataH = (uint16_t)nodata;
    c.noFlowH = (uint16_t)noflow;
    c.limit1 = (uint32_t)lim1;
    c.limit2 = (uint32_t)lim2;
    c.weakDbm = (int16_t)weak;
    c.remEnabled = server_.arg("remen").length() > 0;
    c.remDay = (uint8_t)remday;
    c.remFrom = (uint8_t)remfrom;
    c.remTo = (uint8_t)remto;
    al_->save();
    handleAlarmsPage("Сохранено.");
  }

  // ---------- История ----------
  // Настройка периодических записей истории
  void historyCfgForm() {
    put("<details><summary>Запись истории</summary><form method=\"POST\" action=\"/history/cfg\">");
    putCheck("per", "Записывать в течение дня", hist_->periodicOn());
    putNum("ivl", "Каждые, часов (1-12)", 1, 12, hist_->interval());
    put("<button type=\"submit\">Сохранить</button></form>"
        "<p class=\"mut\">Запись за день делается всегда, в 23:55 по местному времени. Чем чаще записи, тем подробнее график по часам "
        "и тем быстрее заполняется память. Новый шаг действует только для новых записей.</p></details>");
  }

  void handleHistoryCfg() {
    bool on = server_.arg("per").length() > 0;
    int hours = server_.arg("ivl").toInt();
    if (hours < 1 || hours > 12) { handleHistoryPage("Ошибка: интервал от 1 до 12 часов."); return; }
    hist_->setPeriodic(on, (uint8_t)hours);
    handleHistoryPage("Сохранено.");
  }

  void handleHistoryPage(const char* msg = nullptr) {
    pageHead(TAB_HISTORY, "История", msg, false, true);
    put("<div class=\"card\"><div class=\"chips\"><button data-d=\"1\">24 ч</button><button data-d=\"7\">7 дн.</button>"
        "<button data-d=\"30\">30 дн.</button><button data-d=\"60\">60 дн.</button></div>"
        "<div class=\"two\"><div><label for=\"from\">С</label><input type=\"date\" id=\"from\"></div>"
        "<div><label for=\"to\">По</label><input type=\"date\" id=\"to\"></div></div>"
        "<label for=\"sn\">Счётчик</label><select id=\"sn\">");
    for (uint8_t i = 0; i < meters_->count(); i++) {
      MeterData m;
      if (!meters_->get(i, m)) continue;
      putf("<option value=\"%lu\" data-t=\"%u\" data-two=\"%u\" data-dec=\"%u\" data-a=\"", (unsigned long)m.id, (unsigned)m.type,
           m.twoTariff ? 1u : 0u, (unsigned)m.dec);
      put(esc(String(tariffRu(m, 1))));
      put("\" data-b=\"");
      put(esc(String(tariffRu(m, 2))));
      putf("\">%s № %lu</option>", typeRu(m.type), (unsigned long)m.id);
    }
    put("<option value=\"\">Все</option>");
    put(R"hist(</select>
<a class="btn sec" id="dl" href="/history.csv?dl=1">Скачать CSV</a></div>
<div class="card" id="gcard"><h2>Расход</h2>
<div class="seg"><button id="gd">По дням</button><button id="ghr">По часам</button></div>
<div class="day" id="dn" hidden><button class="sec" id="dp" aria-label="Предыдущий день">‹</button><b id="dt"></b><button class="sec" id="dx" aria-label="Следующий день">›</button></div>
<div class="rd" id="rd" aria-live="polite"></div><div id="gr"></div><p class="mut" id="gn"></p></div>
<div class="card"><h2>Записи</h2><div class="mut" id="hinfo" role="status">Загрузка...</div>
<table id="ht"><thead><tr><th>Дата и время</th><th>Счётчик</th><th>Тариф 1</th><th>Тариф 2</th>
<th>Темп.</th><th>Батарея</th><th>Сигнал</th><th>Возраст</th></tr></thead><tbody></tbody></table>
<button class="sec" id="more" hidden>Показать ещё</button></div>
)hist");
    // шаг записи нужен подписи под графиком
    putf("<script>const STEP=%u,PER=%d;\n", (unsigned)hist_->interval(), hist_->periodicOn() ? 1 : 0);
    put(R"hist(
const $=i=>document.getElementById(i),TN={1:'Газ',2:'Вода',4:'Тепло'};
const L=['','','Тариф 1','Тариф 2','Темп.','Батарея','Сигнал','Возраст'];
let rows=[],pos=0,req=0;
const NM={};[...$('sn').options].forEach(o=>{if(o.value)NM[o.value]=o.dataset;});   // названия тарифов по номеру счётчика
function loc(d){return d.getFullYear()+'-'+String(d.getMonth()+1).padStart(2,'0')+'-'+String(d.getDate()).padStart(2,'0');}
function setRange(days){const t=new Date(),f=new Date(t.getTime()-days*86400000);$('from').value=loc(f);$('to').value=loc(t);mark(days);}
function mark(d){document.querySelectorAll('[data-d]').forEach(b=>{const on=b.dataset.d==d;b.className=on?'':'sec';b.setAttribute('aria-pressed',on);});}
function more(){
 const tb=document.querySelector('#ht tbody');
 rows.slice(pos,pos+100).forEach(l=>{const c=l.split(','),tr=tb.insertRow();
  [c[0].split('-').reverse().join('.')+' '+(c[9]||''),(TN[c[2]]||c[2])+' № '+c[1],c[3]||'—',c[4]||'—',c[5]?c[5]+' °C':'—',c[6]+' %',c[7]+' dBm',c[8]==='999'?'нет данных':(c[8]?c[8]+' ч':'—')]
  .forEach((x,i)=>{const d=tr.insertCell();d.textContent=x;d.dataset.l=L[i];
   if(i==2||i==3){const n=NM[c[1]]||{};d.dataset.l=i==3?n.b||L[3]:c[4]?n.a||L[2]:'Показания';d.className=i==3?(c[4]?'kc':'no'):(c[4]?'kh':'kt');}});});
 pos+=100;$('more').hidden=pos>=rows.length;
}
// ---- график: расход это разница соседних записей, сами записи на плате не меняются ----
const DAY=864e5,iso=t=>new Date(t).toISOString().slice(0,10),ts=(d,h)=>Date.parse(d+'T'+(h||'23:55')+':00Z');
const dm=t=>iso(t).slice(8)+'.'+iso(t).slice(5,7),hm=t=>new Date(t).toISOString().slice(11,16);
let iv=[],hours=false,day=0;
function meta(){const d=$('sn').selectedOptions[0].dataset,w=d.t==2;
 return {two:d.two==1,a:d.a,b:d.b,k:w?1000:1,u:w?'л':(d.t==4?'ГДж':'м³'),dec:w?Math.max(0,d.dec-3):+d.dec};}
const fmt=(v,m)=>v.toFixed(m.dec)+' '+m.u;
// интервалы между записями; строки с возрастом 999 дописаны после простоя и расхода не показывают
function parse(all){
 const m=meta();let p=all.map(l=>l.split(',')).filter(c=>c[8]!=='999'&&c[3]!==''&&(!m.two||c[4]!==''))
  .map(c=>({t:ts(c[0],c[9]),a:+c[3],b:m.two?+c[4]:0})).sort((x,y)=>x.t-y.t);
 p=p.filter((x,i)=>i==p.length-1||p[i+1].t-x.t>18e5);   // 23:55 и 00:00 это одна граница суток
 iv=[];for(let i=1;i<p.length;i++){const x=p[i-1],y=p[i],a=(y.a-x.a)*m.k,b=(y.b-x.b)*m.k;
  if(a>=0&&b>=0)iv.push({s:x.t,e:y.t,a,b});}            // показания уменьшились: счётчик заменён
}
function svg(n,o,par){const e=document.createElementNS('http://www.w3.org/2000/svg',n);for(const k in o)e.setAttribute(k,o[k]);par.append(e);return e;}
function nice(v){const p=10**Math.floor(Math.log10(v));return [1,1.5,2,2.5,3,4,5,6,8,10].map(x=>x*p).find(x=>x>=v);}
function read(head,a,b){
 const m=meta(),l=document.createElement('div'),h=document.createElement('div'),v=document.createElement('b');
 h.className='mut';h.textContent=head;v.textContent=a===null?'—':fmt(a+b,m);
 if(m.two)[[m.a,a,'--gh'],[m.b,b,'--gc']].forEach(x=>{const q=document.createElement('span'),w=document.createElement('i');w.className='sw';w.style.background='var('+x[2]+')';
  q.append(w,x[0]+' '+(x[1]===null?'—':fmt(x[1],m)));l.append(q);});
 $('rd').replaceChildren(h,v,l);}
function draw(){
 const on=!!$('sn').value;$('gcard').hidden=!on;if(!on)return;
 const from=ts($('from').value,'00:00'),to=ts($('to').value,'00:00'),m=meta();
 $('gd').className=hours?'':'on';$('ghr').className=hours?'on':'';$('gd').setAttribute('aria-pressed',!hours);$('ghr').setAttribute('aria-pressed',hours);
 $('dn').hidden=!hours;day=Math.min(Math.max(day,from),to);
 let bars=[],note='',head;
 if(hours){
  $('dt').textContent=dm(day)+'.'+iso(day).slice(0,4);$('dp').disabled=day<=from;$('dx').disabled=day>=to;
  // длиннее 12 часов: по часам такой расход не разложить
  bars=iv.filter(x=>x.s>=day-3e5&&x.s<day+DAY-3e5&&x.e-x.s<=DAY/2).map(x=>({x0:(x.s-day)/DAY,x1:Math.min(1,(x.e-day)/DAY),a:x.a,b:x.b,n:hm(x.s)+' – '+hm(x.e)}));
  head='За день по записям';
  if(!bars.length)note='За этот день нет записей по часам.';
  else if(STEP>1)note='Запись идёт каждые '+STEP+' ч, поэтому один столбик это '+STEP+' ч.';
  if(!PER)note='Запись в течение дня выключена, есть только одна запись в сутки. Включите её ниже.';
 }else{
  const n=Math.round((to-from)/DAY)+1,d=Array.from({length:Math.max(0,n)},()=>null);let lost=0;
  iv.forEach(x=>{const i=Math.floor(((x.s+x.e)/2-from)/DAY);
   if(x.e-x.s>26*36e5){if(x.e>from&&x.s<to+DAY)lost+=x.a+x.b;return;}
   if(i>=0&&i<n){d[i]=d[i]||{a:0,b:0};d[i].a+=x.a;d[i].b+=x.b;}});
  bars=d.map((v,i)=>({x0:i/n,x1:(i+1)/n,a:v&&v.a,b:v&&v.b,n:dm(from+i*DAY)}));
  head='За период '+dm(from)+' – '+dm(to);
  if(!d.some(x=>x))note='Для графика нужны записи хотя бы за двое суток.';
  if(lost>0)note='Ещё '+fmt(lost,m)+' израсходовано за время без записей, по дням этот расход не разложить.';
 }
 const ok=bars.filter(x=>x.a!==null),A=ok.reduce((q,x)=>q+x.a,0),B=ok.reduce((q,x)=>q+x.b,0);
 const rest=()=>read(head,ok.length?A:null,ok.length?B:null);rest();$('gn').textContent=note;
 const g=$('gr');g.replaceChildren();if(!ok.length)return;
 const W=Math.max(g.clientWidth,hours?0:bars.length*4.6+48),H=190,T=10,Y=H-24,X=44,PW=W-X-4,max=nice(Math.max(...ok.map(x=>x.a+x.b))||1);
 const S=svg('svg',{width:W,height:H,role:'group','aria-label':'Расход, '+m.u},g);
 const y=v=>Y-(Y-T)*v/max;
 [0,max/2,max].forEach(v=>{svg('line',{x1:X,x2:W,y1:y(v),y2:y(v)},S);svg('text',{x:X-6,y:y(v)+4,'text-anchor':'end'},S).textContent=+v.toPrecision(3);});
 svg('text',{x:0,y:H-6},S).textContent=m.u;
 const lab=(x,t,a)=>{svg('text',{x,y:H-6,'text-anchor':a||'middle'},S).textContent=t;};
 if(hours)[0,6,12,18,24].forEach(h=>lab(X+PW*h/24,h+':00',h==24?'end':h==0?'start':'middle'));
 else{const k=Math.ceil(bars.length/Math.max(1,Math.floor(PW/48)));bars.forEach((b,i)=>{if(i%k==0&&X+PW*(b.x0+b.x1)/2<W-16)lab(X+PW*(b.x0+b.x1)/2,b.n);});}
 const all=[];
 const pick=i=>{all.forEach((e,j)=>e.classList.toggle('dim',i!==null&&i!=j));if(i===null)rest();else read(bars[i].n+(bars[i].a===null?', нет записей':''),bars[i].a,bars[i].b);};
 bars.forEach((b,i)=>{
  const x0=X+PW*b.x0,w=PW*(b.x1-b.x0),bw=Math.min(24,Math.max(2,w-2)),x=x0+(w-bw)/2,e=svg('g',{class:'b'},S);all.push(e);
  const col=(v,base,c,top)=>{const h=(Y-T)*v/max;if(h<=0)return;const r=top?Math.min(4,bw/2,h):0,t=base-h;
   svg('path',{fill:'var('+c+')',d:`M${x} ${base}V${t+r}Q${x} ${t} ${x+r} ${t}H${x+bw-r}Q${x+bw} ${t} ${x+bw} ${t+r}V${base}Z`},e);};
  if(b.a!==null){if(m.two){const ha=(Y-T)*b.a/max,g2=ha>3&&b.b>0?2:0;col(b.a-(g2?2*max/(Y-T):0),Y,'--gh',b.b<=0);col(b.b,Y-ha,'--gc',true);}else col(b.a,Y,'--gt',true);}
  const z=svg('rect',{class:'hit',x:x0,y:0,width:w,height:H,tabindex:i==bars.length-1?0:-1,role:'img','aria-label':b.n+': '+(b.a===null?'нет записей':fmt(b.a+b.b,m))},S);
  z.onpointerenter=z.onfocus=z.onclick=()=>pick(i);z.onpointerleave=ev=>{if(ev.pointerType=='mouse')pick(null);};z.onblur=()=>pick(null);
  z.onkeydown=ev=>{const q=ev.key=='ArrowLeft'?-1:ev.key=='ArrowRight'?1:0,h=S.querySelectorAll('.hit');if(q&&h[i+q]){ev.preventDefault();h[i+q].focus();}};
 });
 g.scrollLeft=W;
}
$('gd').onclick=()=>{hours=false;draw();};$('ghr').onclick=()=>{hours=true;draw();};
$('dp').onclick=()=>{day-=DAY;draw();};$('dx').onclick=()=>{day+=DAY;draw();};
addEventListener('resize',()=>{if($('gr').firstChild&&$('gr').clientWidth!=lastW){lastW=$('gr').clientWidth;draw();}});let lastW=0;
async function show(){
 const f=$('from').value,my=++req,tail='&to='+$('to').value+($('sn').value?'&sn='+$('sn').value:''),info=$('hinfo');
 if(!f||!$('to').value)return;
 $('dl').href='/history.csv?from='+f+tail+'&dl=1';info.textContent='Загрузка...';
 try{const r=await fetch('/history.csv?from='+iso(ts(f)-DAY)+tail);
  if(!r.ok){info.textContent='Память истории недоступна';return;}
  const t=await r.text();if(my!=req)return;   // уже выбран другой период
  const all=t.trim().split('\n').slice(1).filter(x=>x);if($('sn').value)parse(all);
  day=ts($('to').value,'00:00');draw();rows=all.filter(x=>x.slice(0,10)>=f).reverse();pos=0;
  document.querySelector('#ht tbody').replaceChildren();$('ht').hidden=!rows.length;more();
  info.textContent=rows.length?'Записей: '+rows.length:'За этот период записей нет';
 }catch(e){if(my==req)info.textContent='Нет связи с прибором';}
}
document.querySelectorAll('[data-d]').forEach(b=>b.onclick=()=>{setRange(+b.dataset.d);show();});
$('from').onchange=$('to').onchange=()=>{mark(0);show();};$('sn').onchange=show;$('more').onclick=more;
setRange(7);show();
</script>
)hist");
    historyCfgForm();
    pageFoot("/history");
  }

  static void csvSend(void* ctx, const char* d, size_t n) {
    ((Svt15Web*)ctx)->put(d, n);
  }

  void handleCsv() {
    if (!hist_->ok()) {
      server_.send(503, "text/plain; charset=utf-8", "LittleFS unavailable");
      return;
    }
    String from = server_.arg("from"), to = server_.arg("to"), sn = server_.arg("sn");
    if (server_.arg("dl").length() > 0) server_.sendHeader("Content-Disposition", "attachment; filename=history.csv");
    server_.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server_.send(200, "text/csv; charset=utf-8", "");
    put("date,sn,type,tariff1,tariff2,temp_c,battery_pct,rssi_dbm,age_h,time\n");
    hist_->csvFilter(validDate(from) ? from.c_str() : "0000-00-00",
                     validDate(to) ? to.c_str() : "9999-99-99",
                     sn.length() > 0 ? (long)sn.toInt() : -1, csvSend, this);
    endOut();
  }

  // ---------- Память ----------
  void handleMemoryPage(const char* msg) {
    pageHead(TAB_SETTINGS, "Память", msg, true);
    if (!hist_->ok()) {
      put("<div class=\"card\">Память истории недоступна: история не ведётся.</div>");
      pageFoot("/memory");
      return;
    }
    size_t tot = hist_->total(), use = hist_->used();
    unsigned pct = tot ? (unsigned)((uint64_t)use * 100 / tot) : 0;
    put("<div class=\"card\">");
    char b[48];
    snprintf(b, sizeof(b), "%u КБ из %u КБ (%u%%)", (unsigned)(use / 1024), (unsigned)(tot / 1024), pct);
    putKv("Занято историей", b);
    snprintf(b, sizeof(b), "%u КБ", (unsigned)((tot - use) / 1024));
    putKv("Свободно", b);
    put("<p class=\"mut\">Когда занята половина, самые старые записи удаляются сами.</p>");
    put("</div><form class=\"card\" method=\"POST\" action=\"/memory/days\">");
    putNum("days", "Хранить историю, дней (1-365)", 1, 365, hist_->days());
    put("<button type=\"submit\">Сохранить</button></form>"
        "<form class=\"card\" method=\"POST\" action=\"/memory/clean\"><label for=\"bf\">Удалить записи старше даты</label>"
        "<input id=\"bf\" name=\"before\" type=\"date\" required>");
    putCheck("yes", "Подтверждаю удаление", false);
    put("<button type=\"submit\" class=\"red\">Удалить</button>"
        "<p class=\"mut\">Чтобы удалить всю историю, укажите дату в будущем.</p></form>");
    pageFoot("/memory");
  }

  void handleMemoryDays() {
    int d = server_.arg("days").toInt();
    if (d < 1 || d > 365) {
      handleMemoryPage("Ошибка: срок хранения от 1 до 365 дней.");
      return;
    }
    hist_->setDays((uint16_t)d);
    handleMemoryPage("Сохранено.");
  }

  void handleMemoryClean() {
    String before = server_.arg("before");
    if (!validDate(before)) {
      handleMemoryPage("Ошибка: укажите дату.");
      return;
    }
    if (server_.arg("yes").length() == 0) {
      handleMemoryPage("Отметьте подтверждение удаления.");
      return;
    }
    handleMemoryPage(hist_->trimBefore(before.c_str()) ? "Старые записи удалены." : "Не удалось удалить записи.");
  }

  WebServer server_;
  static const size_t OUT_HEAD = 6, OUT_SIZE = 1024;
  char out_[OUT_HEAD + OUT_SIZE + 2];   // буфер ответа: длина куска, данные, перевод строки
  size_t outLen_ = 0;
  uint32_t waited_ = 0;
  MeterManager* meters_ = nullptr;
  WifiManager* wifi_ = nullptr;
  TimeManager* clk_ = nullptr;
  HistoryManager* hist_ = nullptr;
  AlertManager* al_ = nullptr;
  bool resetPending_ = false;      // после сброса: перезапуск платы
  uint32_t resetAt_ = 0;
  MeterCfgStore* store_ = nullptr;
  TelegramManager* tg_ = nullptr;
  bool restartAp_ = false;
  uint32_t restartAt_ = 0;
  bool applySta_ = false;
  uint32_t applyStaAt_ = 0;
};
