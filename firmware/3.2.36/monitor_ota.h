// Обновление прошивки файлом через страницу /update.
// Код обновления (6 цифр) создаётся на плате и виден только на её экране: 3 минуты после открытия
// страницы /update (кнопки не нужны) или в окне информации: обе кнопки коротко, вторая страница.
// Файл проверяется до записи: нужен образ программы (не merged.bin) для этой же платы и дисплея.
// Новая версия пишется во второй раздел. Если она не запустилась или не видит настройки и историю,
// плата возвращается к прежней.
#pragma once
#include <WebServer.h>
#include <Update.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_random.h>
#include "monitor_common.h"
#include "monitor_telegram.h"   // RadioPause

#define SVT_OTA_TRIES    5          // неверных кодов подряд
#define SVT_OTA_LOCK_MS  600000UL   // пауза после них
#define SVT_OTA_SHOW_MS  180000UL   // сколько код виден на экране после открытия страницы
#define SVT_OTA_CHECK_MS 60000UL    // сколько новая версия должна проработать, чтобы остаться

#define SVT_STR2(x) #x
#define SVT_STR(x) SVT_STR2(x)
// Метка внутри файла прошивки: по ней обновление узнаёт плату и дисплей
#define SVT_IMAGE_TAG "SVT15-MONITOR|" BOARD_NAME "|display " SVT_STR(DISPLAY_TYPE) "|"
static const char SVT_IMAGE_MARK[] __attribute__((used)) = SVT_IMAGE_TAG;

// Решение, оставить ли новую версию, принимаем сами после проверки (см. OtaManager::loop)
extern "C" bool verifyRollbackLater() { return true; }

// Разбор файла по кускам: заголовок образа и метка, которая может попасть на границу кусков
class OtaImageCheck {
 public:
  void reset() { pos_ = 0; match_ = 0; found_ = false; }

  // false: файл не подходит (проверяется первый кусок)
  bool feed(const uint8_t* d, size_t n) {
    if (pos_ == 0) {
      if (n < 36 || d[0] != 0xE9) return false;
      if ((uint16_t)(d[12] | (d[13] << 8)) != CONFIG_IDF_FIRMWARE_CHIP_ID) return false;
      const uint8_t app[4] = {0x32, 0x54, 0xCD, 0xAB};      // описание программы; у загрузчика и merged.bin другое
      if (memcmp(d + 32, app, 4) != 0) return false;
    }
    pos_ += n;
    const char* tag = SVT_IMAGE_TAG;
    const size_t len = sizeof(SVT_IMAGE_TAG) - 1;
    for (size_t i = 0; i < n && !found_; i++) {
      if ((char)d[i] == tag[match_]) match_++;
      else match_ = (char)d[i] == tag[0] ? 1 : 0;           // «SV» внутри метки больше не встречается, полный поиск не нужен
      if (match_ == len) found_ = true;
    }
    return true;
  }
  bool found() const { return found_; }
  size_t size() const { return pos_; }

 private:
  size_t pos_ = 0, match_ = 0;
  bool found_ = false;
};

static const char SVT_OTA_PAGE[] = R"rawliteral(<!doctype html>
<html lang="ru"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Обновление прошивки</title><style>
:root{color-scheme:light dark;--bg:#f4f6fa;--card:#fff;--fg:#1a1a1a;--mut:#5b6472;--line:#d5dae3;--acc:#1557b8;--bad:#c62828;--ok:#1a7f37}
@media(prefers-color-scheme:dark){:root{--bg:#101318;--card:#1a1f27;--fg:#eceff4;--mut:#9aa5b5;--line:#2c3440;--acc:#4b8df0;--bad:#ff7b72;--ok:#4cc76a}}
*{box-sizing:border-box}body{margin:0;padding:16px;font:16px/1.45 system-ui,sans-serif;background:var(--bg);color:var(--fg)}
main{max-width:520px;margin:0 auto}h1{font-size:22px;margin:8px 0 12px}a{color:var(--acc)}
.c{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:16px}
label{display:block;margin:14px 0 6px;font-weight:600}input{width:100%;font:inherit;padding:12px;border:1px solid var(--line);border-radius:10px;background:var(--bg);color:var(--fg)}
button{width:100%;margin-top:18px;min-height:48px;font:inherit;font-weight:600;border:0;border-radius:12px;background:var(--acc);color:#fff}button:disabled{opacity:.5}
.m{color:var(--mut);font-size:14px}progress{width:100%;height:14px;margin-top:14px}#s{margin-top:12px;font-weight:600}.bad{color:var(--bad)}.ok{color:var(--ok)}
</style></head><body><main><p><a href="/">На главную</a></p><h1>Обновление прошивки</h1><div class="c">
<div id="info" class="m">Загрузка...</div>
<form id="f"><label for="code">Код с экрана прибора</label>
<input id="code" inputmode="numeric" maxlength="6" autocomplete="off" placeholder="6 цифр">
<div class="m">Код сейчас показан на экране прибора, он виден 3 минуты. <a href="/update">Показать ещё раз</a></div>
<label for="file">Файл прошивки</label><input id="file" type="file" accept=".bin">
<div class="m">Нужен файл .ino.bin. Файлы merged, bootloader и partitions не подходят.</div>
<button id="go">Обновить</button></form>
<progress id="p" max="100" value="0" hidden></progress><div id="s" role="status"></div></div></main><script>
const $=i=>document.getElementById(i);
const say=(t,c)=>{$('s').textContent=t;$('s').className=c||''};
const info=async()=>{const d=await(await fetch('/update/info',{cache:'no-store'})).json();return d};
fetch('/update/show',{method:'POST'}).catch(()=>{});
info().then(d=>{$('info').textContent='Сейчас: '+d.ver+', сборка '+d.build+'. '+(d.ready?'Место под файл: '+Math.floor(d.max/1024)+' КБ.':d.why)+(d.back?' Прошлое обновление не запустилось, плата вернулась к прежней версии.':'');if(!d.ready)$('go').disabled=true}).catch(()=>{$('info').textContent='Прибор не отвечает'});
$('f').onsubmit=async e=>{e.preventDefault();const c=$('code').value.trim(),f=$('file').files[0];
if(!/^\d{6}$/.test(c))return say('Введите 6 цифр кода','bad');if(!f)return say('Выберите файл','bad');
$('go').disabled=true;say('Проверка кода...');
try{const r=await(await fetch('/update/check?size='+f.size+'&code='+c,{method:'POST'})).json();if(!r.ok){$('go').disabled=false;return say(r.msg,'bad')}}catch(x){$('go').disabled=false;return say('Прибор не отвечает','bad')}
const d=new FormData();d.append('fw',f);const x=new XMLHttpRequest();$('p').hidden=false;
x.upload.onprogress=v=>{$('p').value=v.loaded*100/v.total;say('Загрузка '+Math.floor(v.loaded*100/v.total)+'%. Не выключайте прибор.')};
x.onload=()=>{let r={ok:false,msg:'Ответ не разобран'};try{r=JSON.parse(x.responseText)}catch(e){}if(!r.ok){$('go').disabled=false;return say(r.msg,'bad')}wait()};
x.onerror=()=>{$('go').disabled=false;say('Связь прервалась. Прежняя версия продолжает работать, попробуйте ещё раз.','bad')};
x.open('POST','/update?size='+f.size+'&code='+c);x.send(d)};
async function wait(){say('Файл записан, прибор перезапускается...');const t=Date.now();
while(Date.now()-t<180000){await new Promise(r=>setTimeout(r,3000));try{const d=await info();
if(d.pending)say('Новая версия запустилась, идёт проверка (около минуты). Не выключайте прибор.');
else if(d.back&&d.up*1000<Date.now()-t+1500)return say('Новая версия не прошла проверку, прибор вернулся к прежней.','bad');
else if(d.up*1000<Date.now()-t+1500)return say('Готово: '+d.ver+', сборка '+d.build,'ok')}catch(e){}}
say('Прибор не ответил за 3 минуты. Проверьте его экран.','bad')}
</script></body></html>)rawliteral";

class OtaManager {
 public:
  typedef void (*ProgressFn)(int pct, const char* text);   // рисует ход обновления на экране
  typedef void (*SaveFn)();                                // сохранить показания перед перезапуском

  // historyOk: открылась ли история в этом запуске
  void begin(WebServer* s, bool historyOk, ProgressFn progress, SaveFn save) {
    server_ = s;
    progress_ = progress;
    save_ = save;
    historyOk_ = historyOk;
    bool had = false;
    Preferences p;
    if (p.begin("svt15ota", false)) {
      uint32_t c = p.getUInt("code", 0);
      had = c >= 100000 && c <= 999999;
      if (!had) {
        c = 100000 + esp_random() % 900000;
        p.putUInt("code", c);
      }
      needHistory_ = p.getBool("hist", false);
      snprintf(code_, sizeof(code_), "%lu", (unsigned long)c);
      p.end();
    }
    esp_ota_img_states_t st;
    pending_ = esp_ota_get_state_partition(esp_ota_get_running_partition(), &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY;
    healthy_ = had && (historyOk || !needHistory_);        // прежняя версия оставила код: настройки читаются
    SVT_SERIAL.printf("OTA: %s, image %s%s\n", slot() ? "ready" : "no second app partition", SVT_IMAGE_MARK,
                      pending_ ? ", new version on trial" : "");

    s->on("/update", HTTP_GET, [this]() { server_->send_P(200, "text/html; charset=utf-8", SVT_OTA_PAGE); });
    s->on("/update/info", HTTP_GET, [this]() { info(); });
    s->on("/update/show", HTTP_POST, [this]() {            // код появляется на экране, в ответе его нет
      showMs_ = millis();
      show_ = true;
      reply(true, "ok");
    });
    s->on("/update/check", HTTP_POST, [this]() {
      const char* e = refuse();
      reply(e == nullptr, e ? e : "ok");
    });
    s->on("/update", HTTP_POST, [this]() { finish(); }, [this]() { upload(); });
  }

  const char* code() const { return code_; }

  // Показывать ли сейчас код на весь экран
  bool showCode() {
    if (show_ && millis() - showMs_ > SVT_OTA_SHOW_MS) show_ = false;
    return show_ && code_[0];
  }

  void loop() {
    uint32_t now = millis();
    if (pending_ && (!healthy_ || now > SVT_OTA_CHECK_MS)) {
      pending_ = false;
      if (healthy_) {
        esp_ota_mark_app_valid_cancel_rollback();
        SVT_SERIAL.println("OTA: new version confirmed");
      } else {
        SVT_SERIAL.println("OTA: settings or history not readable, going back to the previous version");
        SVT_SERIAL.flush();
        esp_ota_mark_app_invalid_rollback_and_reboot();
      }
    }
    if (restartAt_ && (int32_t)(now - restartAt_) >= 0) {
      if (save_) save_();
      SVT_RESTART();
    }
  }

 private:
  // Второй раздел программы; нет его: разметка старая, обновление только по кабелю
  static const esp_partition_t* slot() {
    const esp_partition_t* n = esp_ota_get_next_update_partition(nullptr);
    return n && n != esp_ota_get_running_partition() ? n : nullptr;
  }

  // Причина отказа или nullptr
  const char* refuse() {
    if (lockMs_ && millis() - lockMs_ < SVT_OTA_LOCK_MS) return "Слишком много неверных кодов. Подождите 10 минут.";
    lockMs_ = 0;
    if (!code_[0] || server_->arg("code") != code_) {
      if (++tries_ >= SVT_OTA_TRIES) { tries_ = 0; lockMs_ = millis() ? millis() : 1; }
      return "Неверный код. Посмотрите его на экране прибора.";
    }
    tries_ = 0;
    if (pending_) return "Прошлое обновление ещё проверяется. Подождите минуту.";
    if (restartAt_) return "Прибор перезапускается.";
    const esp_partition_t* n = slot();
    if (!n) return "Нет второго раздела: нужна одна прошивка по кабелю с новой разметкой.";
    long size = server_->arg("size").toInt();
    if (size > (long)n->size) return "Файл не помещается в раздел программы.";
    return nullptr;
  }

  void info() {
    const esp_partition_t* n = slot();
    char b[420];
    snprintf(b, sizeof(b), "{\"ver\":\"%s\",\"build\":\"%s\",\"up\":%lu,\"ready\":%s,\"max\":%lu,\"pending\":%s,\"back\":%s,\"why\":\"%s\"}",
             SVT15_LCD_VERSION, __DATE__ " " __TIME__, (unsigned long)(millis() / 1000UL), n ? "true" : "false",
             n ? (unsigned long)n->size : 0UL, pending_ ? "true" : "false",
             esp_ota_get_last_invalid_partition() ? "true" : "false",
             n ? "" : "Обновление по воздуху появится после одной прошивки по кабелю с новой разметкой.");
    server_->sendHeader("Cache-Control", "no-store");
    server_->send(200, "application/json; charset=utf-8", b);
  }

  void reply(bool ok, const char* msg) {
    char b[256];
    snprintf(b, sizeof(b), "{\"ok\":%s,\"msg\":\"%s\"}", ok ? "true" : "false", msg);
    server_->send(200, "application/json; charset=utf-8", b);
  }

  void fail(const char* e) {
    if (err_) return;
    err_ = e;
    if (Update.isRunning()) Update.abort();
    SVT_SERIAL.printf("OTA: stopped, %s\n", Update.errorString());
  }

  void radio(bool on) { if (svtRadio) svtRadio(on); }

  void upload() {
    HTTPUpload& u = server_->upload();
    if (u.status == UPLOAD_FILE_START) {
      done_ = false;
      err_ = refuse();
      if (err_) return;
      check_.reset();
      total_ = server_->arg("size").toInt();
      pct_ = -1;
      radio(false);                       // приём счётчиков на время записи не нужен, память нужна
      SVT_SERIAL.println("OTA: upload started");
      if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) fail("Не удалось подготовить раздел для записи.");
    } else if (u.status == UPLOAD_FILE_WRITE) {
      if (err_) return;
      if (!check_.feed(u.buf, u.currentSize)) { fail("Это не файл программы для этой платы. Нужен файл .ino.bin."); return; }
      if (Update.write(u.buf, u.currentSize) != u.currentSize) { fail("Ошибка записи во флеш-память."); return; }
      feedLoopWDT();
      int pct = total_ > 0 ? (int)((uint64_t)check_.size() * 100 / total_) : 0;
      if (pct > 100) pct = 100;
      if (pct != pct_ && progress_) { pct_ = pct; progress_(pct, "Не выключайте"); }
    } else if (u.status == UPLOAD_FILE_END) {
      if (err_) return;
      if (!check_.found()) { fail("Файл от другой платы, дисплея или старой версии."); return; }
      if (!Update.end(true)) { fail("Файл повреждён, проверка не прошла."); return; }
      done_ = true;
    } else if (u.status == UPLOAD_FILE_ABORTED) {
      fail("Загрузка прервана.");
      radio(true);
    }
  }

  void finish() {
    if (!done_) {
      radio(true);
      reply(false, err_ ? err_ : "Файл не получен.");
      err_ = nullptr;
      return;
    }
    done_ = false;
    show_ = false;
    Preferences p;
    if (p.begin("svt15ota", false)) {
      p.putBool("hist", historyOk_);      // новая версия должна открыть историю, если она открыта сейчас
      p.end();
    }
    reply(true, "ok");
    if (progress_) progress_(100, "Перезапуск");
    SVT_SERIAL.println("OTA: written, restarting");
    restartAt_ = millis() + 1500UL;
    if (!restartAt_) restartAt_ = 1;
  }

  WebServer* server_ = nullptr;
  ProgressFn progress_ = nullptr;
  SaveFn save_ = nullptr;
  OtaImageCheck check_;
  char code_[12] = "";
  const char* err_ = nullptr;
  bool done_ = false, pending_ = false, healthy_ = false, historyOk_ = false, needHistory_ = false;
  uint8_t tries_ = 0;
  uint32_t lockMs_ = 0;
  uint32_t restartAt_ = 0;
  bool show_ = false;
  uint32_t showMs_ = 0;
  long total_ = 0;
  int pct_ = -1;
};
