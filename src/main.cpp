#include <Arduino.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <PubSubClient.h>
#include <DNSServer.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#ifdef BOARD_WT32_ETH01
#include <ETH.h>
#endif
#include <new>
#include <stdarg.h>

#include "board.h"
#include "crypto_util.h"
#include "fw_verify.h"
#include "position.h"
#include "radio.h"
#include "rooms.h"
#include "secure_api.h"
#include "web_auth.h"
#include "web_pages.h"

#define MAX_CH 128
#define LOG_LINES 60
#define REPEATS_NORMAL 2
#define REPEATS_AOK 8
#define REPEATS_TAP 3
#define MIN_STEP 5
#define RADIO_MS_SOMFY 490
#define RADIO_MS_AOK 525

struct Config {
  String ssid, pass, ssid2, pass2;
  String apPass = "shutters";
  String authKey;
  bool pwSet = false;
  bool webOn = true;
  bool dhcp = true;
  String ip, mask, gw;
  String mqttHost = "0.0.0.0";
  uint16_t mqttPort = 1883;
  String mqttUser, mqttPass;
  String clientId;
  String deviceName;
  String topic;
  bool discovery = false;
  uint8_t link = 0;
  float freq = 433.42;
  float freqAok = 433.92;
  uint8_t pSck = DEF_SCK, pMiso = DEF_MISO, pMosi = DEF_MOSI, pCs = DEF_CS, pGdo0 = DEF_GDO0;
} cfg;

struct Shutter {
  bool en = false;
  uint32_t id = 0;
  uint16_t code = 1;
  uint8_t proto = 0;
  uint8_t pair = 0;
  int16_t state = -1;
  uint8_t room = 0;
  bool grp = false;
  bool posEn = false;
  uint32_t downMs = 0, upMs = 0;
  String name;
} sh[MAX_CH];

Travel travel[MAX_CH];

struct Calib {
  int ch = -1;
  int8_t dir = 0;
  uint32_t start = 0;
} cal;

#define CAL_MIN_MS 1000
#define CAL_MAX_MS 300000

bool posReady(int i) { return sh[i].posEn && sh[i].downMs && sh[i].upMs; }

String defaultName(int i) { return String("Shutter ") + i; }

String fullName(int i) {
  String full = Rooms::name(sh[i].room);
  if (!full.length()) return sh[i].name;
  full += ' ';
  full += sh[i].name;
  return full;
}

Preferences prefs;
#define IDLE_CLIENT_MS 2000
#define IDLE_BUSY_MS 500
#define LISTEN_BACKLOG 8
class DongleServer : public WebServer {
 public:
  explicit DongleServer(int port) : WebServer(port) {
    _server.~WiFiServer();
    new (&_server) WiFiServer(port, LISTEN_BACKLOG);
  }
  void dropIdleClient() {
    if (_currentStatus != HC_WAIT_READ || _currentClient.available()) return;
    uint32_t idle = millis() - _statusChange;
    if (idle < IDLE_CLIENT_MS && (idle < IDLE_BUSY_MS || !_server.hasClient())) return;
    _currentClient.stop();
    _currentClient = WiFiClient();
    _currentStatus = HC_NONE;
  }
  void noDelay() { _server.setNoDelay(true); }
};
DongleServer server(80);

struct Pending {
  bool on = false;
  bool has = false;
  int code = 0;
  const char *type = nullptr;
  String body;
};
Pending pending;

void respond(int code, const char *type, const String &body) {
  if (!pending.on) return server.send(code, type, body);
  if (pending.has) return;
  pending.has = true;
  pending.code = code;
  pending.type = type;
  pending.body = body;
}

void flushPending() {
  if (!pending.has) return;
  server.send(pending.code, pending.type, pending.body);
  pending = Pending();
}
DNSServer dns;
WiFiClient net;
PubSubClient mqtt(net);

#define LED_PIN 2
#define BOOT_PIN 0
#if HAS_LED
#define ledSet(on) digitalWrite(LED_PIN, (on) ? HIGH : LOW)
#else
#define ledSet(on) ((void)0)
#endif
#define AP_GRACE_MS 120000
#define AP_MAX_MS 600000
bool apOn = false, apTimed = false;
uint32_t apUntil = 0, apStarted = 0, apGraceAt = 0, apMaxMs = AP_MAX_MS;
bool staUp = false, altToggle = false;
uint32_t lastAttempt = 0;
#define WINDOW_MS (20UL * 60 * 1000)
uint32_t setupFrom = 0;
bool setupOpen() { return millis() - setupFrom < WINDOW_MS; }
#ifdef BOARD_WT32_ETH01
volatile bool ethHasIp = false;
bool ethUp = false;
void setupEth();
#else
const bool ethUp = false;
#endif
bool netUp() { return staUp || ethUp; }
IPAddress netIP() {
#ifdef BOARD_WT32_ETH01
  if (ethUp) return ETH.localIP();
#endif
  return WiFi.localIP();
}
bool radioOk = false;
uint8_t radioVer = 0;
uint32_t lastRadioCheck = 0;
uint32_t rebootAt = 0;
uint32_t lastMqttTry = 0;
bool haBirthPending = false;
const char *otaError = nullptr;
FwVerifier fwVerifier;

String logBuf[LOG_LINES];
uint32_t logCount = 0;
SemaphoreHandle_t logLock = nullptr;
SemaphoreHandle_t stateLock = nullptr;
TaskHandle_t radioTaskHandle = nullptr;

void lockState() { xSemaphoreTakeRecursive(stateLock, portMAX_DELAY); }
void unlockState() { xSemaphoreGiveRecursive(stateLock); }

void logf(const char *fmt, ...) {
  char msg[160];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(msg, sizeof(msg), fmt, ap);
  va_end(ap);
  uint32_t s = millis() / 1000;
  char line[200];
  snprintf(line, sizeof(line), "[%02u:%02u:%02u] %s", (unsigned)(s / 3600), (unsigned)((s / 60) % 60), (unsigned)(s % 60), msg);
  xSemaphoreTake(logLock, portMAX_DELAY);
  logBuf[logCount % LOG_LINES] = line;
  logCount++;
  Serial.println(line);
  xSemaphoreGive(logLock);
}

String deviceSuffix() {
  char b[8];
  snprintf(b, sizeof(b), "%06X", (uint32_t)(ESP.getEfuseMac() >> 24));
  return String(b);
}

String deviceId() {
  if (cfg.deviceName.length()) return "shutter-" + cfg.deviceName;
  return "ShuttersDongle-" + deviceSuffix();
}

String defaultTopic() {
  if (cfg.deviceName.length()) return "shutters-" + cfg.deviceName;
  return "shutters-" + deviceSuffix();
}

String topicOf(const char *kind, const String &tail) { return String(kind) + "/" + cfg.topic + "/" + tail; }

String stateTopic(int ch) { return topicOf("stat", String("shutter/") + ch); }

static String clean(String s, size_t maxLen = 32) {
  String o;
  for (size_t i = 0; i < s.length() && o.length() < maxLen; i++) {
    char c = s[i];
    if (c >= 32 && c != '"' && c != '\\' && c != '<' && c != '>') o += c;
  }
  return o;
}

static String cleanDeviceName(String s) {
  String o;
  for (size_t i = 0; i < s.length() && o.length() < 20; i++) {
    char c = s[i];
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-') o += c;
    else if (c >= 'A' && c <= 'Z') o += (char)(c - 'A' + 'a');
  }
  return o;
}

bool radioPinsOk(const int a[5]) {
  for (int i = 0; i < 5; i++) {
    int p = a[i];
    if (p < 0 || p > 39 || (p >= 6 && p <= 11) || p == 0 || p == 1 || p == 3) return false;
    if (i != 1 && p >= 34) return false;
#ifdef BOARD_WT32_ETH01
    if (p == 16 || p == 18 || p == 19 || p == 21 || p == 22 || p == 23 || p == 25 || p == 26 || p == 27) return false;
    if (i == 1 && p == 12) return false;
#else
    if (p == 2) return false;
#endif
    for (int k = 0; k < i; k++)
      if (a[k] == p) return false;
  }
  return true;
}

void loadConfig() {
  prefs.begin("cfg", true);
  cfg.ssid = prefs.getString("ssid", "");
  cfg.pass = prefs.getString("pass", "");
  cfg.ssid2 = prefs.getString("ssid2", "");
  cfg.pass2 = prefs.getString("pass2", "");
  cfg.apPass = prefs.getString("apass", "shutters");
  cfg.authKey = prefs.getString("akey", "");
  cfg.pwSet = prefs.getBool("pwset", false);
  cfg.webOn = prefs.getBool("web", true);
  cfg.dhcp = prefs.getBool("dhcp", true);
  cfg.ip = prefs.getString("ip", "");
  cfg.mask = prefs.getString("mask", "255.255.255.0");
  cfg.gw = prefs.getString("gw", "");
  cfg.mqttHost = prefs.getString("mhost", "0.0.0.0");
  cfg.mqttPort = prefs.getUShort("mport", 1883);
  cfg.mqttUser = prefs.getString("muser", "");
  cfg.mqttPass = prefs.getString("mpass", "");
  char def[32];
  snprintf(def, sizeof(def), "ShuttersDongle-%s", deviceSuffix().c_str());
  cfg.clientId = prefs.getString("cid", def);
  if (cfg.clientId.startsWith("SomfyDongle-")) cfg.clientId = def;
  cfg.deviceName = prefs.getString("dname", "");
  cfg.topic = prefs.getString("topic", defaultTopic());
  cfg.discovery = prefs.getBool("disc", false);
  cfg.link = prefs.getUChar("link", 0);
  cfg.freq = prefs.getFloat("freq", 433.42);
  cfg.freqAok = prefs.getFloat("freq_aok", 433.92);
  cfg.pSck = prefs.getUChar("p_sck", DEF_SCK);
  cfg.pMiso = prefs.getUChar("p_miso", DEF_MISO);
  cfg.pMosi = prefs.getUChar("p_mosi", DEF_MOSI);
  cfg.pCs = prefs.getUChar("p_cs", DEF_CS);
  cfg.pGdo0 = prefs.getUChar("p_gdo0", DEF_GDO0);
  prefs.end();
  int saved[5] = {cfg.pSck, cfg.pMiso, cfg.pMosi, cfg.pCs, cfg.pGdo0};
  if (!radioPinsOk(saved)) {
    cfg.pSck = DEF_SCK; cfg.pMiso = DEF_MISO; cfg.pMosi = DEF_MOSI; cfg.pCs = DEF_CS; cfg.pGdo0 = DEF_GDO0;
  }
}

void saveConfig() {
  prefs.begin("cfg", false);
  prefs.putString("ssid", cfg.ssid);
  prefs.putString("pass", cfg.pass);
  prefs.putString("ssid2", cfg.ssid2);
  prefs.putString("pass2", cfg.pass2);
  prefs.putString("apass", cfg.apPass);
  prefs.putString("akey", cfg.authKey);
  prefs.putBool("pwset", cfg.pwSet);
  prefs.putBool("web", cfg.webOn);
  prefs.putBool("dhcp", cfg.dhcp);
  prefs.putString("ip", cfg.ip);
  prefs.putString("mask", cfg.mask);
  prefs.putString("gw", cfg.gw);
  prefs.putString("mhost", cfg.mqttHost);
  prefs.putUShort("mport", cfg.mqttPort);
  prefs.putString("muser", cfg.mqttUser);
  prefs.putString("mpass", cfg.mqttPass);
  prefs.putString("cid", cfg.clientId);
  prefs.putString("dname", cfg.deviceName);
  prefs.putString("topic", cfg.topic);
  prefs.putBool("disc", cfg.discovery);
  prefs.putUChar("link", cfg.link);
  prefs.putFloat("freq", cfg.freq);
  prefs.putFloat("freq_aok", cfg.freqAok);
  prefs.putUChar("p_sck", cfg.pSck);
  prefs.putUChar("p_miso", cfg.pMiso);
  prefs.putUChar("p_mosi", cfg.pMosi);
  prefs.putUChar("p_cs", cfg.pCs);
  prefs.putUChar("p_gdo0", cfg.pGdo0);
  prefs.end();
}

static const char *shKey(char *k, char field, int i) {
  snprintf(k, 8, "%c%d", field, i);
  return k;
}

void loadShutters() {
  uint32_t chip = (uint32_t)(ESP.getEfuseMac() >> 24) & 0xFFFF;
  char k[8];
  prefs.begin("sh", true);
  for (int i = 0; i < MAX_CH; i++) {
    sh[i].en = prefs.getBool(shKey(k, 'e', i), false);
    sh[i].id = prefs.getUInt(shKey(k, 'i', i), (chip << 8) | i);
    sh[i].code = prefs.getUShort(shKey(k, 'c', i), 1);
    sh[i].state = prefs.getShort(shKey(k, 's', i), -1);
    sh[i].proto = prefs.getUChar(shKey(k, 'p', i), 0);
    sh[i].pair = prefs.getUChar(shKey(k, 'q', i), 0);
    sh[i].name = prefs.isKey(shKey(k, 'n', i)) ? prefs.getString(k) : defaultName(i);
    sh[i].room = prefs.getUChar(shKey(k, 'r', i), 0);
    sh[i].grp = prefs.getBool(shKey(k, 'g', i), false);
    sh[i].posEn = prefs.getBool(shKey(k, 'x', i), false);
    sh[i].downMs = prefs.getUInt(shKey(k, 'd', i), 0);
    sh[i].upMs = prefs.getUInt(shKey(k, 'u', i), 0);
  }
  prefs.end();
  for (int i = 0; i < MAX_CH; i++) {
    if (!Rooms::exists(sh[i].room)) sh[i].room = 0;
    if (!sh[i].room) sh[i].grp = false;
  }
}

void saveShutter(int i, bool withIdentity) {
  char k[8];
  Preferences prefs;
  prefs.begin("sh", false);
  prefs.putUShort(shKey(k, 'c', i), sh[i].code);
  prefs.putShort(shKey(k, 's', i), sh[i].state);
  if (withIdentity) {
    prefs.putBool(shKey(k, 'e', i), sh[i].en);
    prefs.putUInt(shKey(k, 'i', i), sh[i].id);
    prefs.putUChar(shKey(k, 'p', i), sh[i].proto);
    prefs.putUChar(shKey(k, 'q', i), sh[i].pair);
    prefs.putString(shKey(k, 'n', i), sh[i].name);
    prefs.putUChar(shKey(k, 'r', i), sh[i].room);
    prefs.putBool(shKey(k, 'g', i), sh[i].grp);
    prefs.putBool(shKey(k, 'x', i), sh[i].posEn);
    prefs.putUInt(shKey(k, 'd', i), sh[i].downMs);
    prefs.putUInt(shKey(k, 'u', i), sh[i].upMs);
  }
  prefs.end();
}

enum Cmd { C_UP, C_DOWN, C_STOP, C_SHADE, C_LEARN, C_POS, C_NONE };

Cmd parseCmd(String p) {
  p.trim();
  p.toUpperCase();
  if (p == "UP" || p == "OPEN") return C_UP;
  if (p == "DOWN" || p == "CLOSE") return C_DOWN;
  if (p == "STOP") return C_STOP;
  if (p == "SHADE") return C_SHADE;
  if (p == "LEARN") return C_LEARN;
  if (p == "POS") return C_POS;
  return C_NONE;
}

struct Job {
  uint8_t ch;
  Cmd cmd;
  uint8_t arg;
};
#define QUEUE_LEN 32
Job queue[QUEUE_LEN];
volatile uint8_t qHead = 0, qTail = 0;

bool enqueue(uint8_t ch, Cmd cmd, uint8_t arg = 0) {
  uint8_t next = (qHead + 1) % QUEUE_LEN;
  if (next == qTail) return false;
  queue[qHead] = {ch, cmd, arg};
  qHead = next;
  return true;
}

volatile bool pubDirty[MAX_CH];

void publishState(int ch) { pubDirty[ch] = true; }

void flushStates() {
  for (int i = 0; i < MAX_CH; i++) {
    if (!pubDirty[i]) continue;
    pubDirty[i] = false;
    if (!mqtt.connected() || sh[i].state < 0) continue;
    mqtt.publish(stateTopic(i).c_str(), String(sh[i].state).c_str(), true);
  }
}

void somfyTap(uint8_t ch, uint8_t cmd, uint8_t repeats) {
  Shutter &s = sh[ch];
  uint8_t f[7];
  Radio::buildFrame(f, s.id, s.code, cmd);
  Radio::transmit(f, repeats);
  s.code++;
  saveShutter(ch, false);
}

bool sendRadio(uint8_t ch, Cmd cmd) {
  Shutter &s = sh[ch];
  if (s.proto == 1) {
    uint8_t ac;
    const char *name;
    switch (cmd) {
      case C_UP: ac = Radio::AOK_UP; name = "UP"; break;
      case C_DOWN: ac = Radio::AOK_DOWN; name = "DOWN"; break;
      case C_STOP: ac = Radio::AOK_STOP; name = "STOP"; break;
      case C_LEARN: ac = s.pair ? Radio::AOK_PROGRAM : Radio::AOK_UP; name = "LEARN"; break;
      default: logf("ch%u: command not supported by A-OK", ch); return false;
    }
    Radio::transmitAOK(s.id, s.code, ac, REPEATS_AOK);
    logf("ch%u A-OK %s id=%06X addr=%04X", ch, name, (unsigned)s.id, s.code);
    return true;
  }
  uint8_t code;
  const char *name;
  switch (cmd) {
    case C_UP: code = CMD_UP; name = "UP"; break;
    case C_DOWN: code = CMD_DOWN; name = "DOWN"; break;
    case C_STOP: code = CMD_MY; name = "STOP"; break;
    case C_SHADE: code = CMD_MY; name = "SHADE"; break;
    case C_LEARN: code = CMD_PROG; name = "LEARN"; break;
    default: return false;
  }
  somfyTap(ch, code, REPEATS_NORMAL);
  logf("ch%u %s id=%06X code=%u jitter=%uus", ch, name, (unsigned)s.id, (unsigned)(uint16_t)(s.code - 1), (unsigned)Radio::lastTxMaxLateUs());
  return true;
}

float positionNow(uint8_t ch, uint32_t now) {
  const Travel &t = travel[ch];
  if (t.dir) return Position::at(t, now, sh[ch].downMs, sh[ch].upMs);
  return sh[ch].state;
}

void startTravel(uint8_t ch, uint8_t target, bool timed, uint32_t t0) {
  Shutter &s = sh[ch];
  Travel &t = travel[ch];
  float from = t.dir ? Position::at(t, t0, s.downMs, s.upMs) : s.state < 0 ? (target ? 0.0f : 100.0f) : (float)s.state;
  int16_t then = t.then;
  t = Travel();
  t.then = then;
  t.from = from;
  t.target = target;
  t.start = t0;
  t.timed = timed;
  t.dir = target > from ? 1 : target < from ? -1 : 0;
  s.state = t.dir && t.then >= 0 ? t.then : target;
  if (!t.dir) saveShutter(ch, false);
  publishState(ch);
}

void haltTravel(uint8_t ch, uint32_t t0) {
  Shutter &s = sh[ch];
  s.state = (int16_t)lroundf(positionNow(ch, t0));
  travel[ch] = Travel();
  saveShutter(ch, false);
  publishState(ch);
}

void moveTo(uint8_t ch, uint8_t target) {
  Shutter &s = sh[ch];
  Travel &t = travel[ch];
  if (target > 100) target = 100;
  if (s.state < 0 && !t.dir && target != 0 && target != 100) {
    uint32_t t0 = millis();
    if (!sendRadio(ch, C_UP)) return;
    t.then = target;
    startTravel(ch, 0, false, t0);
    logf("ch%u position unknown, opening fully before moving to %u%%", ch, target);
    return;
  }
  uint32_t now = millis();
  float cur = positionNow(ch, now);
  t.then = -1;
  if (target == 0 || target == 100) {
    Cmd c = target ? C_DOWN : C_UP;
    if (!sendRadio(ch, c)) return;
    startTravel(ch, target, false, now);
    return;
  }
  int8_t dir = target > cur ? 1 : target < cur ? -1 : 0;
  if (!dir) {
    if (t.dir) {
      if (!sendRadio(ch, C_STOP)) return;
      haltTravel(ch, now);
    }
    return;
  }
  if (t.dir == dir) {
    startTravel(ch, target, true, now);
    logf("ch%u new target %u%%", ch, target);
    return;
  }
  uint8_t step = Position::minStep(dir > 0 ? s.downMs : s.upMs, s.proto == 1 ? RADIO_MS_AOK : RADIO_MS_SOMFY, MIN_STEP);
  if (fabsf(target - cur) < step) {
    int snapped = dir > 0 ? (int)ceilf(cur) + step : (int)floorf(cur) - step;
    snapped = constrain(snapped, 0, 100);
    logf("ch%u %u%% is closer than the minimum step of %u%%, moving to %d%%", ch, target, step, snapped);
    target = snapped;
    if (target == 0 || target == 100) {
      if (!sendRadio(ch, target ? C_DOWN : C_UP)) return;
      startTravel(ch, target, false, now);
      return;
    }
  }
  if (!sendRadio(ch, dir > 0 ? C_DOWN : C_UP)) return;
  startTravel(ch, target, true, now);
  logf("ch%u moving to %u%%", ch, target);
}

void execute(uint8_t ch, Cmd cmd, uint8_t arg) {
  if (!radioOk) {
    logf("ch%u: radio not available, command dropped", ch);
    return;
  }
  Shutter &s = sh[ch];
  if (cmd == C_POS) {
    if (cal.ch == ch) cal = Calib();
    if (posReady(ch)) moveTo(ch, arg);
    return;
  }
  bool calStart = arg && (cmd == C_UP || cmd == C_DOWN);
  if (cal.ch == ch && !calStart) cal = Calib();
  uint32_t t0 = millis();
  if (!sendRadio(ch, cmd)) return;
  if (calStart) {
    travel[ch] = Travel();
    cal.ch = ch;
    cal.dir = cmd == C_DOWN ? 1 : -1;
    cal.start = t0;
    logf("ch%u calibration: timing %s", ch, cmd == C_DOWN ? "down" : "up");
    saveShutter(ch, false);
    return;
  }
  if (!posReady(ch)) {
    if (cmd == C_UP) s.state = 0;
    else if (cmd == C_DOWN) s.state = 100;
    else if (cmd == C_SHADE && s.proto == 0) s.state = 90;
    saveShutter(ch, false);
    publishState(ch);
    return;
  }
  travel[ch].then = -1;
  switch (cmd) {
    case C_UP: startTravel(ch, 0, false, t0); break;
    case C_DOWN: startTravel(ch, 100, false, t0); break;
    case C_STOP:
    case C_SHADE:
      if (travel[ch].dir) haltTravel(ch, t0);
      else if (s.proto == 0) startTravel(ch, 0, false, t0);
      break;
    default: break;
  }
}

void positionLoop() {
  for (int i = 0; i < MAX_CH; i++) {
    Travel &t = travel[i];
    if (!t.dir) continue;
    Shutter &s = sh[i];
    uint32_t now = millis();
    if (!Position::arrived(t, now, s.downMs, s.upMs)) continue;
    if (t.timed) {
      if (!radioOk) {
        haltTravel(i, now);
        continue;
      }
      uint32_t sentAt = millis();
      sendRadio(i, C_STOP);
      haltTravel(i, sentAt);
    } else {
      s.state = t.target;
      int16_t then = t.then;
      t = Travel();
      saveShutter(i, false);
      publishState(i);
      if (then >= 0 && radioOk) moveTo(i, then);
    }
  }
}

enum SeqKind { SQ_NONE, SQ_UNPAIR };
struct Seq {
  SeqKind kind = SQ_NONE;
  uint8_t ch = 0, step = 0;
  uint32_t start = 0, stepStart = 0;
} seq;

uint32_t seqTotalMs() { return sh[seq.ch].proto == 1 ? 8500 : 6000; }

void publishDiscovery(int only = -1);

uint32_t freshRemoteId(int forCh) {
  uint32_t id;
  bool clash;
  do {
    id = esp_random() & 0xFFFFFF;
    clash = id == 0;
    for (int i = 0; !clash && i < MAX_CH; i++)
      if (i != forCh && sh[i].id == id) clash = true;
  } while (clash);
  return id;
}

void wipeChannel(int ch) {
  Shutter &s = sh[ch];
  s.en = false;
  s.proto = 0;
  s.pair = 0;
  s.id = freshRemoteId(ch);
  s.code = 1;
  s.state = -1;
  s.name = defaultName(ch);
  s.room = 0;
  s.grp = false;
  s.posEn = false;
  s.downMs = s.upMs = 0;
  travel[ch] = Travel();
  if (cal.ch == ch) cal = Calib();
  saveShutter(ch, true);
  if (mqtt.connected()) {
    mqtt.publish(stateTopic(ch).c_str(), "", true);
    publishDiscovery(ch);
  }
  logf("ch%d deleted", ch);
}

bool startUnpair(uint8_t ch) {
  if (seq.kind != SQ_NONE || !radioOk) return false;
  seq = Seq();
  seq.kind = SQ_UNPAIR;
  seq.ch = ch;
  seq.start = seq.stepStart = millis();
  logf("ch%u unpair started", ch);
  return true;
}

void seqLoop() {
  if (seq.kind == SQ_NONE) return;
  uint32_t now = millis();
  Shutter &s = sh[seq.ch];

  if (s.proto == 0) {
    switch (seq.step) {
      case 0: {
        uint8_t f[7];
        Radio::buildFrame(f, s.id, s.code, CMD_PROG);
        Radio::transmit(f, 19, true);
        s.code++;
        seq.step = 1;
        seq.stepStart = now;
        break;
      }
      case 1:
        if (now - seq.stepStart > 1500) {
          somfyTap(seq.ch, CMD_PROG, REPEATS_TAP);
          seq.step = 2;
          seq.stepStart = millis();
        }
        break;
      default:
        if (now - seq.stepStart > 800) {
          wipeChannel(seq.ch);
          seq.kind = SQ_NONE;
        }
    }
  } else {
    switch (seq.step) {
      case 0:
        Radio::transmitAOK(s.id, s.code, Radio::AOK_STOP, 8);
        if (millis() - seq.stepStart >= 5000) {
          seq.step = 1;
          seq.stepStart = millis();
        }
        break;
      case 1:
        if (now - seq.stepStart > 1500) {
          seq.step = 2;
          seq.stepStart = now;
        }
        break;
      case 2:
        Radio::transmitAOK(s.id, s.code, Radio::AOK_PROGRAM, 8);
        if (millis() - seq.stepStart >= 1000) {
          seq.step = 3;
          seq.stepStart = millis();
        }
        break;
      default:
        if (now - seq.stepStart > 500) {
          wipeChannel(seq.ch);
          seq.kind = SQ_NONE;
        }
    }
  }
}

String discoveryMac() {
  String mac = WiFi.macAddress();
  mac.replace(":", "");
  return mac;
}

String discoveryTopic(int i, const String &mac) { return "homeassistant/cover/shuttersdongle_" + mac + "_" + i + "/config"; }

void publishDiscoveryFor(int i, const String &mac) {
  String base = discoveryTopic(i, mac);
  if (!sh[i].en) {
    mqtt.publish(base.c_str(), "", true);
    return;
  }
  String cmd = topicOf("cmd", String("shutter/") + i);
  String st = stateTopic(i);
  String p = "{\"name\":\"" + fullName(i) + "\",\"unique_id\":\"shuttersdongle_" + mac + "_" + i + "\"";
  p += ",\"command_topic\":\"" + cmd + "\",\"state_topic\":\"" + st + "\"";
  p += ",\"payload_open\":\"UP\",\"payload_close\":\"DOWN\",\"payload_stop\":\"STOP\"";
  p += ",\"position_topic\":\"" + st + "\",\"position_open\":0,\"position_closed\":100";
  if (posReady(i)) p += ",\"set_position_topic\":\"" + cmd + "\"";
  p += ",\"state_open\":\"0\",\"state_closed\":\"100\"";
  p += ",\"availability_topic\":\"" + topicOf("tele", "LWT") + "\"";
  p += ",\"payload_available\":\"Online\",\"payload_not_available\":\"Offline\"";
  p += ",\"device\":{\"identifiers\":[\"shuttersdongle_" + mac + "\"],\"name\":\"Shutters Dongle\",\"manufacturer\":\"DIY\",\"model\":\"" BOARD_MODEL "\"}}";
  mqtt.publish(base.c_str(), p.c_str(), true);
}

void publishDiscovery(int only) {
  if (!cfg.discovery) return;
  String mac = discoveryMac();
  if (only >= 0) {
    publishDiscoveryFor(only, mac);
    return;
  }
  for (int i = 0; i < MAX_CH; i++)
    if (sh[i].en) publishDiscoveryFor(i, mac);
}

void clearDiscovery() {
  String mac = discoveryMac();
  for (int i = 0; i < MAX_CH; i++)
    if (sh[i].en) mqtt.publish(discoveryTopic(i, mac).c_str(), "", true);
}

void onMqtt(char *topic, byte *payload, unsigned int len) {
  String t = topic;
  if (t == "homeassistant/status") {
    if (len == 6 && memcmp(payload, "online", 6) == 0) haBirthPending = true;
    return;
  }
  int pos = t.lastIndexOf('/');
  if (pos < 0 || t.substring(0, pos) != "cmd/" + cfg.topic + "/shutter") return;
  String chStr = t.substring(pos + 1);
  bool numeric = chStr.length() > 0;
  for (size_t i = 0; numeric && i < chStr.length(); i++)
    if (!isDigit(chStr[i])) numeric = false;
  int ch = numeric ? chStr.toInt() : -1;
  String body;
  for (unsigned i = 0; i < len; i++) body += (char)payload[i];
  Cmd c = parseCmd(body);
  uint8_t arg = 0;
  bool digits = body.length() > 0 && body.length() <= 3;
  for (size_t i = 0; digits && i < body.length(); i++)
    if (!isDigit(body[i])) digits = false;
  if (digits && body.toInt() <= 100) {
    c = C_POS;
    arg = body.toInt();
  }
  if (ch < 0 || ch >= MAX_CH || !sh[ch].en || c == C_NONE || (c == C_POS && !posReady(ch))) {
    logf("MQTT ignored: %s = %s", topic, body.c_str());
    return;
  }
  if (!enqueue(ch, c, arg)) logf("queue full, dropped ch%d", ch);
}

void mqttLoop() {
  if (cfg.link != 1 || cfg.mqttHost == "0.0.0.0" || cfg.mqttHost.length() == 0 || !netUp()) return;
  if (mqtt.connected()) {
    mqtt.loop();
    if (haBirthPending) {
      haBirthPending = false;
      logf("HA online, resending discovery");
      publishDiscovery();
      for (int i = 0; i < MAX_CH; i++)
        if (sh[i].en) publishState(i);
    }
    return;
  }
  if (millis() - lastMqttTry < 5000 && lastMqttTry != 0) return;
  lastMqttTry = millis();
  logf("MQTT connecting to %s:%u", cfg.mqttHost.c_str(), cfg.mqttPort);
  mqtt.setServer(cfg.mqttHost.c_str(), cfg.mqttPort);
  String lwt = topicOf("tele", "LWT");
  bool ok = cfg.mqttUser.length()
                ? mqtt.connect(cfg.clientId.c_str(), cfg.mqttUser.c_str(), cfg.mqttPass.c_str(), lwt.c_str(), 0, true, "Offline")
                : mqtt.connect(cfg.clientId.c_str(), nullptr, nullptr, lwt.c_str(), 0, true, "Offline");
  if (!ok) {
    logf("MQTT failed, rc=%d", mqtt.state());
    return;
  }
  mqtt.publish(lwt.c_str(), "Online", true);
  mqtt.subscribe(topicOf("cmd", "shutter/+").c_str());
  mqtt.subscribe("homeassistant/status");
  if (cfg.discovery) publishDiscovery();
  else clearDiscovery();
  for (int i = 0; i < MAX_CH; i++)
    if (sh[i].en) publishState(i);
  logf("MQTT connected");
}

void sendPage(const char *body) {
  String page = FPSTR(PAGE_HEAD);
  page += FPSTR(body);
  page += FPSTR(PAGE_TAIL);
  respond(200, "text/html", page);
}

String jsonEsc(const String &s) {
  String o;
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"' || c == '\\') {
      o += '\\';
      o += c;
    } else if ((uint8_t)c >= 32) {
      o += c;
    }
  }
  return o;
}

#define MAX_SESS 1
#define SESSION_MS (3600UL * 1000)
struct WebSession {
  String token, key;
  uint32_t at = 0, ip = 0;
  void clear() { *this = WebSession(); }
} sessions[MAX_SESS];
WebSession *curSess = nullptr;
uint8_t sessNext = 0;
#define MAX_TOKENS 2
#define TOKEN_MS (24UL * 3600 * 1000)
ApiSession apiSessions[MAX_TOKENS];
ApiSession *curApi = nullptr;
uint64_t curSeq = 0;
String apiBody;
uint8_t tokNext = 0;
#define TICKET_MS 120000
String updTicket;
uint32_t updTicketAt = 0;
bool otaByTicket = false;
#define MAX_NONCES 8
#define NONCE_MS 30000
String nonces[MAX_NONCES];
uint32_t nonceAt[MAX_NONCES];
uint8_t nonceNext = 0;
#define FAIL_SLOTS 12
#define GLOBAL_FAILS 20
#define GLOBAL_WINDOW_MS 60000
struct LoginFail {
  uint32_t ip = 0;
  uint8_t n = 0;
  uint32_t at = 0;
  bool trusted = false;
} loginFails[FAIL_SLOTS];
uint32_t failWindowAt = 0;
uint8_t failsInWindow = 0;

void redirect(const char *to) {
  server.sendHeader("Location", to, true);
  respond(302, "text/plain", "");
}

bool viaAp() { return apOn && server.client().localIP() == WiFi.softAPIP(); }

String macHex();

#define KDF_ROUNDS 50000

String deriveKey(const String &pw) { return pbkdf2Hex(pw, "shuttersdongle:" + macHex(), KDF_ROUNDS); }

void ensureAuthKey() {
  if (cfg.authKey.length() == 64) return;
  uint32_t t = millis();
  cfg.authKey = deriveKey(cfg.apPass);
  saveConfig();
  logf("API key derived in %u ms", (unsigned)(millis() - t));
}

bool hostOk() {
  if (viaAp()) return true;
  String h = server.hostHeader();
  int colon = h.lastIndexOf(':');
  if (colon >= 0) h = h.substring(0, colon);
  h.toLowerCase();
  if (!h.length()) return true;
  IPAddress ip;
  if (ip.fromString(h)) return true;
  String id = deviceId();
  id.toLowerCase();
  return h == id || h.startsWith(id + ".");
}

void secHeaders() {
  server.sendHeader("X-Frame-Options", "DENY");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.sendHeader("Referrer-Policy", "no-referrer");
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("Content-Security-Policy",
                    "default-src 'self'; script-src 'self' 'unsafe-inline'; style-src 'self' 'unsafe-inline'; img-src 'self' data:; "
                    "frame-ancestors 'none'; form-action 'self'");
}

bool cookieOk() {
  curSess = nullptr;
  if (!server.hasHeader("Cookie")) return false;
  String c = server.header("Cookie");
  int p = -1, from = 0;
  while (true) {
    p = c.indexOf("sid=", from);
    if (p < 0) break;
    if (p == 0 || c[p - 1] == ' ' || c[p - 1] == ';') break;
    from = p + 4;
  }
  if (p < 0) return false;
  String tok = c.substring(p + 4);
  int e = tok.indexOf(';');
  if (e >= 0) tok = tok.substring(0, e);
  tok.trim();
  if (tok.length() != 32) return false;
  for (WebSession &x : sessions) {
    if (x.token.length() != 32 || !safeEq(x.token, tok)) continue;
    if ((uint32_t)(millis() - x.at) > SESSION_MS) return false;
    if (x.ip != (uint32_t)server.client().remoteIP()) return false;
    x.at = millis();
    curSess = &x;
    return true;
  }
  return false;
}

String bearer() {
  String h = server.header("Authorization");
  if (!h.startsWith("Bearer ")) return "";
  String tok = h.substring(7);
  tok.trim();
  return tok.length() == 32 ? tok : "";
}

bool ticketOk() {
  String tok = bearer();
  if (!tok.length() || updTicket.length() != 32 || !safeEq(updTicket, tok)) return false;
  updTicket = "";
  return millis() - updTicketAt < TICKET_MS;
}

#define API_BODY_MAX 512

bool apiOk() {
  String tok = bearer();
  if (!tok.length()) return false;
  ApiSession *api = nullptr;
  for (ApiSession &x : apiSessions) {
    if (x.token.length() == 32 && safeEq(x.token, tok) && (uint32_t)(millis() - x.at) <= TOKEN_MS) api = &x;
  }
  if (!api) return false;
  uint64_t seq = strtoull(server.header("X-Seq").c_str(), nullptr, 10);
  const String &d = server.arg("d");
  size_t n = d.length() / 2;
  if (!api->fresh(seq) || n > API_BODY_MAX) return false;
  char head[96];
  snprintf(head, sizeof(head), "q:%llu:%s:%s:", (unsigned long long)seq, server.method() == HTTP_GET ? "GET" : "POST", server.uri().c_str());
  if (!safeEq(server.header("X-Sig"), hmacHex(api->mac, head, (const uint8_t *)d.c_str(), d.length()))) return false;
  uint8_t buf[API_BODY_MAX];
  if (n && !fromHex(d, buf, n)) return false;
  api->mark(seq);
  apiCrypt(api->enc, 'q', seq, buf, n);
  apiBody = String();
  apiBody.reserve(n);
  for (size_t i = 0; i < n; i++) apiBody += (char)buf[i];
  curApi = api;
  curSeq = seq;
  return true;
}

String reqArg(const char *name) {
  if (!curApi) return server.arg(name);
  size_t len = strlen(name);
  const char *p = apiBody.c_str();
  while (*p) {
    const char *end = strchr(p, '&');
    if (!end) end = p + strlen(p);
    if (strncmp(p, name, len) == 0 && p[len] == '=') {
      String o;
      for (const char *q = p + len + 1; q < end; q++) {
        if (*q == '+') o += ' ';
        else if (*q == '%' && q + 2 < end) {
          char h[3] = {q[1], q[2], 0};
          o += (char)strtoul(h, nullptr, 16);
          q += 2;
        } else o += *q;
      }
      return o;
    }
    if (!*end) break;
    p = end + 1;
  }
  return "";
}

void reply(int code, const char *type, String &body) {
  if (!curApi) return respond(code, type, body);
  uint8_t *buf = (uint8_t *)body.begin();
  apiCrypt(curApi->enc, 'r', curSeq, buf, body.length());
  char head[48];
  snprintf(head, sizeof(head), "r:%llu:%d:", (unsigned long long)curSeq, code);
  server.sendHeader("X-Sig", hmacHex(curApi->mac, head, buf, body.length()));
  respond(code, "application/octet-stream", body);
}

void reply(int code, const char *type, const char *text) {
  String body(text);
  reply(code, type, body);
}

uint32_t lockMs(uint8_t n) { return n < 5 ? 1000 : min<uint32_t>(1000UL << min(n - 4, 9), 300000); }

bool slotLocked(const LoginFail &f) { return f.n && millis() - f.at < lockMs(f.n); }

LoginFail *failSlot(bool create) {
  uint32_t ip = server.client().remoteIP();
  LoginFail *pick = nullptr;
  uint32_t pickAge = 0;
  for (LoginFail &f : loginFails) {
    bool used = f.n || f.trusted;
    if (used && f.ip == ip) return &f;
    if (f.trusted || slotLocked(f)) continue;
    uint32_t age = used ? millis() - f.at : UINT32_MAX;
    if (!pick || age > pickAge) {
      pick = &f;
      pickAge = age;
    }
  }
  if (!create || !pick) return nullptr;
  *pick = LoginFail();
  pick->ip = ip;
  return pick;
}

bool deviceUnderAttack() {
  if (millis() - failWindowAt > GLOBAL_WINDOW_MS) failsInWindow = 0;
  return failsInWindow >= GLOBAL_FAILS;
}

bool loginLocked() {
  LoginFail *f = failSlot(false);
  if (f && slotLocked(*f)) return true;
  return deviceUnderAttack() && !(f && f->trusted);
}

void loginFailed(const char *what) {
  if (millis() - failWindowAt > GLOBAL_WINDOW_MS) {
    failWindowAt = millis();
    failsInWindow = 0;
  }
  if (failsInWindow < 255) failsInWindow++;
  uint8_t n = 0;
  if (LoginFail *f = failSlot(true)) {
    if (f->n < 255) f->n++;
    f->at = millis();
    n = f->n;
  }
  logf("%s login failed from %s (%u in a row)", what, server.client().remoteIP().toString().c_str(), n);
}

void loginOk() {
  LoginFail *f = failSlot(true);
  if (!f) return;
  f->n = 0;
  f->trusted = true;
  f->at = millis();
}

uint32_t webSeen = 0;

bool webOpen() { return cfg.webOn || !cfg.pwSet || setupOpen() || millis() - webSeen < WINDOW_MS; }

bool authed() {
  if (!cfg.pwSet || !webOpen() || !cookieOk()) return false;
  webSeen = millis();
  return true;
}

static const char WEB_OFF[] = "The web interface is off: turn it on in Home Assistant, or power the dongle off and on (or press BOOT briefly on ESP32) and open it within 20 minutes";

bool allowed(bool apiToken = false) {
  curApi = nullptr;
  if (!hostOk()) {
    respond(403, "text/plain", "bad host");
    return false;
  }
  if (apiToken && cfg.pwSet && apiOk()) return true;
  if (!webOpen()) {
    respond(403, "text/plain", WEB_OFF);
    return false;
  }
  String u = server.uri();
  if (!cfg.pwSet) {
    if (u == "/setpw.html" || u == "/api/setpw") return true;
    redirect("/setpw.html");
    return false;
  }
  if (authed()) return true;
  if (u.startsWith("/api/"))
    respond(401, "text/plain", "login required");
  else
    redirect("/login.html");
  return false;
}

void route(const char *uri, HTTPMethod m, WebServer::THandlerFunction fn, bool apiToken = false) {
  server.on(uri, m, [fn, apiToken]() {
    secHeaders();
    if (!allowed(apiToken)) return;
    lockState();
    pending.on = true;
    fn();
    pending.on = false;
    unlockState();
    flushPending();
  });
}

void openRoute(const char *uri, HTTPMethod m, WebServer::THandlerFunction fn, bool web = false) {
  server.on(uri, m, [fn, web]() {
    secHeaders();
    if (!hostOk()) respond(403, "text/plain", "bad host");
    else if (web && !webOpen()) respond(403, "text/plain", WEB_OFF);
    else fn();
  });
}

#if HAS_LED
static const char SETUP_CLOSED[] = "First setup is closed: press BOOT briefly or power the dongle off and on, then finish within 20 minutes";
#else
static const char SETUP_CLOSED[] = "First setup is closed: power the dongle off and on, then finish within 20 minutes";
#endif

static const char HA_OFF[] = "Home Assistant integration is off (dongle is in MQTT mode)";

void handleChallenge() {
  String n = randomHex(16);
  uint8_t slot = nonceNext++ % MAX_NONCES;
  nonces[slot] = n;
  nonceAt[slot] = millis();
  respond(200, "application/json", "{\"n\":\"" + n + "\"}");
}

bool takeNonce(const String &n) {
  bool fresh = false;
  for (uint8_t i = 0; i < MAX_NONCES; i++) {
    if (n.length() != 32 || nonces[i].length() != 32 || !safeEq(nonces[i], n)) continue;
    fresh = millis() - nonceAt[i] < NONCE_MS;
    nonces[i] = "";
  }
  return fresh;
}

enum Proof { PROOF_OK, PROOF_EXPIRED, PROOF_BAD };

Proof checkProof(const String &key, const char *label, const String &extra = "") {
  const String &n = server.arg("n"), &c = server.arg("c");
  if (!takeNonce(n)) return PROOF_EXPIRED;
  if (c.length() != 32) return PROOF_BAD;
  return safeEq(server.arg("h"), hmacHex(key, String("shuttersdongle-") + label + ":" + n + ":" + c + extra)) ? PROOF_OK : PROOF_BAD;
}

void dropLogins() {
  for (WebSession &x : sessions) x.clear();
  for (ApiSession &x : apiSessions) x.clear();
  updTicket = "";
}

void handleToken() {
  bool update = server.arg("scope") == "update";
  if (cfg.link != 0 && !update) return respond(403, "text/plain", HA_OFF);
  if (!cfg.pwSet) return respond(401, "text/plain", "password not set");
  if (loginLocked()) return respond(429, "text/plain", "too many attempts, wait a moment");
  ensureAuthKey();
  Proof pr = checkProof(cfg.authKey, "auth");
  if (pr == PROOF_EXPIRED) return respond(400, "text/plain", "challenge expired");
  if (pr == PROOF_BAD) {
    loginFailed("API");
    return respond(401, "text/plain", "wrong password");
  }
  loginOk();
  const String &n = server.arg("n"), &c = server.arg("c");
  String t = randomHex(16);
  if (update) {
    updTicket = t;
    updTicketAt = millis();
  } else {
    ApiSession &api = apiSessions[tokNext++ % MAX_TOKENS];
    api.clear();
    api.token = t;
    api.at = millis();
    String ctx = n + ":" + c + ":" + t;
    hmacRaw(cfg.authKey, "shuttersdongle-api-enc:" + ctx, api.enc);
    api.mac = hmacHex(cfg.authKey, "shuttersdongle-api-mac:" + ctx);
  }
  String proof = hmacHex(cfg.authKey, "shuttersdongle-dongle:" + n + ":" + c + ":" + t);
  respond(200, "application/json", "{\"t\":\"" + t + "\",\"p\":\"" + proof + "\"}");
}

void handleLogin() {
  if (!cfg.pwSet) return redirect("/setpw.html");
  if (loginLocked()) return respond(429, "text/plain", "too many attempts, wait a moment");
  ensureAuthKey();
  Proof pr = checkProof(cfg.authKey, "web");
  if (pr == PROOF_EXPIRED) return respond(400, "text/plain", "challenge expired");
  if (pr == PROOF_BAD) {
    loginFailed("web");
    return respond(403, "text/plain", "wrong password");
  }
  loginOk();
  WebSession &ws = sessions[sessNext++ % MAX_SESS];
  ws.token = randomHex(16);
  ws.key = hmacHex(cfg.authKey, "shuttersdongle-session:" + server.arg("n") + ":" + server.arg("c"));
  ws.at = millis();
  ws.ip = server.client().remoteIP();
  server.sendHeader("Set-Cookie", "sid=" + ws.token + "; Path=/; HttpOnly; SameSite=Strict");
  respond(200, "text/plain", "OK");
}

bool unseal(const String &key, const String &hex, uint8_t block, uint8_t *out, size_t len) {
  if (!fromHex(hex, out, len)) return false;
  String base = "shuttersdongle-seal:" + server.arg("n") + ":" + server.arg("c") + ":";
  for (size_t o = 0; o < len; o += 32) {
    uint8_t ks[32];
    hmacRaw(key, base + String((unsigned)(block + o / 32)), ks);
    for (size_t i = 0; i < 32 && o + i < len; i++) out[o + i] ^= ks[i];
  }
  return true;
}

enum Sealed { SEALED_OK, SEALED_MALFORMED, SEALED_CHARS };

Sealed unsealText(const String &key, const String &hex, uint8_t block, size_t len, String &out) {
  uint8_t b[96];
  if (len > sizeof(b) || !unseal(key, hex, block, b, len)) return SEALED_MALFORMED;
  out = "";
  for (size_t i = 0; i < len && b[i]; i++) {
    if (b[i] < 32 || b[i] > 126) return SEALED_CHARS;
    out += (char)b[i];
  }
  return SEALED_OK;
}

void handleSetPw() {
  if (!cfg.pwSet && !setupOpen()) return respond(403, "text/plain", SETUP_CLOSED);
  if (loginLocked()) return respond(429, "text/plain", "Too many attempts, wait a moment");
  const String &sealed = server.arg("p");
  ensureAuthKey();
  Proof pr = checkProof(cfg.authKey, "setpw", ":" + sealed);
  if (pr == PROOF_EXPIRED) return respond(400, "text/plain", "Took too long, try again");
  if (pr == PROOF_BAD) {
    loginFailed("password change");
    return respond(403, "text/plain", "Current password is wrong");
  }
  loginOk();
  String pw;
  Sealed r = unsealText(cfg.authKey, sealed, 0, 64, pw);
  if (r == SEALED_MALFORMED) return respond(400, "text/plain", "Bad request");
  if (r == SEALED_CHARS) return respond(400, "text/plain", "Password: letters, digits and symbols only");
  if (pw.length() < 10 || pw.length() > 63) return respond(400, "text/plain", "Password must be 10 to 63 characters");
  if (pw == "shutters") return respond(400, "text/plain", "Choose a different password than the default one");
  cfg.apPass = pw;
  cfg.authKey = deriveKey(pw);
  cfg.pwSet = true;
  dropLogins();
  saveConfig();
  logf("password changed, rebooting");
  respond(200, "text/plain", "OK");
  rebootAt = millis() + 1500;
}

void handleScanStart() {
  WiFi.scanDelete();
  WiFi.scanNetworks(true, false, false, 300);
  respond(200, "text/plain", "OK");
}

void handleScanGet() {
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) return respond(200, "application/json", "{\"status\":\"run\"}");
  if (n < 0) return respond(200, "application/json", "{\"status\":\"idle\",\"nets\":[]}");
  String j = "{\"status\":\"done\",\"nets\":[";
  bool first = true;
  for (int i = 0; i < n; i++) {
    String ss = WiFi.SSID(i);
    if (!ss.length()) continue;
    bool dup = false;
    for (int k = 0; k < n; k++)
      if (k != i && WiFi.SSID(k) == ss && (WiFi.RSSI(k) > WiFi.RSSI(i) || (WiFi.RSSI(k) == WiFi.RSSI(i) && k < i))) dup = true;
    if (dup) continue;
    if (!first) j += ",";
    first = false;
    j += "{\"ssid\":\"" + jsonEsc(ss) + "\",\"rssi\":" + String(WiFi.RSSI(i)) + ",\"lock\":" + (WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? 0 : 1) + "}";
  }
  WiFi.scanDelete();
  respond(200, "application/json", j + "]}");
}

void handleConfigGet() {
  String j = "{";
  j += "\"fw\":\"" FW_VERSION "\",";
  j += "\"ssid\":\"" + jsonEsc(cfg.ssid) + "\",\"ssid2\":\"" + jsonEsc(cfg.ssid2) + "\",\"dhcp\":" + (cfg.dhcp ? 1 : 0) + ",";
  j += "\"ip\":\"" + cfg.ip + "\",\"mask\":\"" + cfg.mask + "\",\"gw\":\"" + cfg.gw + "\",";
  j += "\"mqtt_host\":\"" + cfg.mqttHost + "\",\"mqtt_port\":" + cfg.mqttPort + ",";
  j += "\"mqtt_user\":\"" + cfg.mqttUser + "\",\"client_id\":\"" + cfg.clientId + "\",";
  j += "\"device_name\":\"" + jsonEsc(cfg.deviceName) + "\",\"ap_name\":\"" + jsonEsc(deviceId()) + "\",";
  j += "\"topic\":\"" + cfg.topic + "\",\"discovery\":" + (cfg.discovery ? 1 : 0) + ",\"link\":" + cfg.link + ",";
  j += "\"freq\":\"" + String(cfg.freq, 2) + "\",\"freq_aok\":\"" + String(cfg.freqAok, 2) + "\",";
  j += "\"pins\":\"" + String(cfg.pSck) + "," + cfg.pMiso + "," + cfg.pMosi + "," + cfg.pCs + "," + cfg.pGdo0 + "\"}";
  respond(200, "application/json", j);
}

#define SEALED_LEN 96

bool sealedSecrets(String plain[3]) {
  static const char *names[3] = {"pass", "pass2", "mqtt_pass"};
  String extra;
  for (const char *name : names) extra += ":" + server.arg(name);
  if (extra.length() == 3) return true;
  if (!curSess || curSess->key.length() != 64) {
    respond(401, "text/plain", "Log in again");
    return false;
  }
  Proof pr = checkProof(curSess->key, "cfg", extra);
  if (pr != PROOF_OK) {
    respond(pr == PROOF_EXPIRED ? 400 : 401, "text/plain", pr == PROOF_EXPIRED ? "Took too long, try again" : "Log in again");
    return false;
  }
  for (uint8_t i = 0; i < 3; i++) {
    const String &sealed = server.arg(names[i]);
    if (!sealed.length()) continue;
    Sealed r = unsealText(curSess->key, sealed, i * (SEALED_LEN / 32), SEALED_LEN, plain[i]);
    if (r != SEALED_OK) {
      respond(400, "text/plain", r == SEALED_CHARS ? "Passwords: letters, digits and symbols only" : "Bad request");
      return false;
    }
  }
  return true;
}

void handleConfigPost() {
  String secret[3];
  if (!sealedSecrets(secret)) return;
  if (secret[0].length() || server.arg("ssid") != cfg.ssid) cfg.pass = secret[0];
  cfg.ssid = server.arg("ssid");
  if (!server.arg("ssid2").length()) {
    cfg.ssid2 = "";
    cfg.pass2 = "";
  } else {
    if (secret[1].length() || server.arg("ssid2") != cfg.ssid2) cfg.pass2 = secret[1];
    cfg.ssid2 = server.arg("ssid2");
  }
  cfg.dhcp = server.hasArg("dhcp");
  cfg.ip = clean(server.arg("ip"));
  cfg.mask = clean(server.arg("mask"));
  cfg.gw = clean(server.arg("gw"));
  String host = clean(server.arg("mqtt_host"));
  if (!host.length()) host = "0.0.0.0";
  uint16_t port = server.arg("mqtt_port").toInt() ? server.arg("mqtt_port").toInt() : 1883;
  if (secret[2].length()) cfg.mqttPass = secret[2];
  else if (host != cfg.mqttHost || port != cfg.mqttPort) cfg.mqttPass = "";
  cfg.mqttHost = host;
  cfg.mqttPort = port;
  cfg.mqttUser = clean(server.arg("mqtt_user"));
  String cid = clean(server.arg("client_id"));
  if (cid.length()) cfg.clientId = cid;
  cfg.deviceName = cleanDeviceName(server.arg("device_name"));
  String tp = clean(server.arg("topic"));
  tp.replace("/", "");
  cfg.topic = tp.length() ? tp : defaultTopic();
  uint8_t linkWas = cfg.link;
  cfg.link = server.arg("link") == "1" ? 1 : 0;
  bool discoveryWas = cfg.discovery;
  cfg.discovery = server.hasArg("discovery");
  if (linkWas == 1 && cfg.link != 1) cfg.discovery = false;
  if (discoveryWas && !cfg.discovery && mqtt.connected()) clearDiscovery();
  if (linkWas != cfg.link) logf("Home Assistant connection: %s", cfg.link ? "MQTT" : "integration");
  float f = server.arg("freq").toFloat();
  if (f > 300 && f < 928) cfg.freq = f;
  f = server.arg("freq_aok").toFloat();
  if (f > 300 && f < 928) cfg.freqAok = f;
  int a[5];
  if (sscanf(server.arg("pins").c_str(), "%d,%d,%d,%d,%d", &a[0], &a[1], &a[2], &a[3], &a[4]) == 5) {
    if (radioPinsOk(a)) {
      cfg.pSck = a[0]; cfg.pMiso = a[1]; cfg.pMosi = a[2]; cfg.pCs = a[3]; cfg.pGdo0 = a[4];
    } else {
      logf("config: rejected invalid radio pins \"%s\"", server.arg("pins").c_str());
    }
  }
  saveConfig();
  respond(200, "text/plain", "OK");
  logf("config saved, rebooting");
  rebootAt = millis() + 1500;
}

void handleShuttersGet() {
  String out;
  out.reserve(MAX_CH * 170);
  out += '[';
  char buf[400];
  for (int i = 0; i < MAX_CH; i++) {
    snprintf(buf, sizeof(buf),
             "%s{\"ch\":%d,\"en\":%d,\"name\":\"%s\",\"proto\":%d,\"pair\":%d,\"id\":\"%06X\",\"code\":%u,\"state\":%d,\"room\":%u,\"grp\":%d,"
             "\"pe\":%d,\"dm\":%u,\"um\":%u,\"mv\":%d,\"cal\":%d}",
             i ? "," : "", i, sh[i].en ? 1 : 0, sh[i].name.c_str(), sh[i].proto, sh[i].pair, (unsigned)sh[i].id, sh[i].code, sh[i].state, sh[i].room,
             sh[i].grp ? 1 : 0, sh[i].posEn ? 1 : 0, (unsigned)sh[i].downMs, (unsigned)sh[i].upMs, travel[i].dir, cal.ch == i ? cal.dir : 0);
    out += buf;
  }
  out += ']';
  respond(200, "application/json", out);
}

void handleShutterSave() {
  int ch = server.arg("ch").toInt();
  if (ch < 0 || ch >= MAX_CH) return respond(400, "text/plain", "bad channel");
  if (seq.kind != SQ_NONE && seq.ch == ch) return respond(409, "text/plain", "busy");
  sh[ch].en = server.arg("en") == "1";
  sh[ch].name = clean(server.arg("name"), 64);
  sh[ch].id = strtoul(server.arg("id").c_str(), nullptr, 16) & 0xFFFFFF;
  sh[ch].proto = server.arg("proto") == "1" ? 1 : 0;
  sh[ch].pair = server.arg("pair") == "1" ? 1 : 0;
  if (server.hasArg("code")) sh[ch].code = (uint16_t)strtoul(server.arg("code").c_str(), nullptr, 10);
  if (server.hasArg("room")) {
    long r = server.arg("room").toInt();
    sh[ch].room = Rooms::exists(r) ? r : 0;
    sh[ch].grp = sh[ch].room && server.arg("grp") == "1";
  }
  if (sh[ch].grp) {
    for (int i = 0; i < MAX_CH; i++) {
      if (i == ch || !sh[i].grp || sh[i].room != sh[ch].room) continue;
      sh[i].grp = false;
      saveShutter(i, true);
    }
  }
  saveShutter(ch, true);
  logf("ch%d saved: %s id=%06X code=%u en=%d", ch, sh[ch].proto ? "A-OK" : "Somfy", (unsigned)sh[ch].id, sh[ch].code, sh[ch].en);
  if (mqtt.connected()) publishDiscovery(ch);
  respond(200, "text/plain", "OK");
}

void handleShutterCmd() {
  int ch = reqArg("ch").toInt();
  Cmd c = parseCmd(reqArg("cmd"));
  uint8_t arg = 0;
  if (c == C_POS) {
    long p = reqArg("pos").toInt();
    if (!reqArg("pos").length() || p < 0 || p > 100) return reply(400, "text/plain", "bad position");
    arg = p;
  }
  if (ch < 0 || ch >= MAX_CH || c == C_NONE) return reply(400, "text/plain", "bad request");
  if (c == C_POS && !posReady(ch)) return reply(409, "text/plain", "position is not calibrated");
  if (!enqueue(ch, c, arg)) return reply(503, "text/plain", "busy, try again");
  reply(200, "text/plain", "OK");
}

void handleShutterPos() {
  int ch = reqArg("ch").toInt();
  if (ch < 0 || ch >= MAX_CH) return reply(400, "text/plain", "bad channel");
  bool on = reqArg("on") == "1";
  if (sh[ch].posEn != on) {
    sh[ch].posEn = on;
    if (!on) {
      travel[ch] = Travel();
      if (cal.ch == ch) cal = Calib();
    }
    saveShutter(ch, true);
    logf("ch%d position %s", ch, on ? "on" : "off");
    if (mqtt.connected()) publishDiscovery(ch);
  }
  reply(200, "text/plain", "OK");
}

void handleCalib() {
  int ch = server.arg("ch").toInt();
  String step = server.arg("step");
  if (ch < 0 || ch >= MAX_CH) return respond(400, "text/plain", "bad channel");
  if (step == "down" || step == "up") {
    if (!sh[ch].posEn) return respond(409, "text/plain", "turn position on first");
    if (!radioOk) return respond(400, "text/plain", "CC1101 not found");
    if (!enqueue(ch, step == "down" ? C_DOWN : C_UP, 1)) return respond(503, "text/plain", "busy, try again");
    return respond(200, "text/plain", "OK");
  }
  if (step == "cancel") {
    if (cal.ch == ch) cal = Calib();
    return respond(200, "text/plain", "OK");
  }
  if (step == "set") {
    String dir = server.arg("dir");
    if (dir != "down" && dir != "up") return respond(400, "text/plain", "bad direction");
    if (!sh[ch].posEn) return respond(409, "text/plain", "turn position on first");
    if (cal.ch == ch) return respond(409, "text/plain", "finish the calibration first");
    if (travel[ch].dir) return respond(409, "text/plain", "wait until the shade stops");
    long ms = server.arg("ms").toInt();
    if (ms < CAL_MIN_MS || ms > CAL_MAX_MS) return respond(400, "text/plain", "travel time must be between 1 and 300 seconds");
    (dir == "down" ? sh[ch].downMs : sh[ch].upMs) = ms;
    logf("ch%d %s travel time set to %ld ms", ch, dir.c_str(), ms);
    saveShutter(ch, true);
    publishState(ch);
    if (mqtt.connected()) publishDiscovery(ch);
    return respond(200, "application/json", "{\"ms\":" + String(ms) + "}");
  }
  if (step != "done") return respond(400, "text/plain", "bad step");
  if (cal.ch != ch) return respond(409, "text/plain", "no calibration is running on this channel");
  uint32_t ms = millis() - cal.start;
  if (ms < CAL_MIN_MS || ms > CAL_MAX_MS) {
    cal = Calib();
    return respond(400, "text/plain", "travel time must be between 1 and 300 seconds");
  }
  Shutter &s = sh[ch];
  if (cal.dir > 0) {
    s.downMs = ms;
    s.state = 100;
  } else {
    s.upMs = ms;
    s.state = 0;
  }
  logf("ch%d calibrated %s: %u ms", ch, cal.dir > 0 ? "down" : "up", (unsigned)ms);
  cal = Calib();
  travel[ch] = Travel();
  saveShutter(ch, true);
  publishState(ch);
  if (mqtt.connected()) publishDiscovery(ch);
  respond(200, "application/json", "{\"ms\":" + String(ms) + "}");
}

static bool channelConfigured(int i);

void handleBackup() {
  String out;
  out.reserve(4096);
  out += "{\"v\":1,\"fw\":\"" FW_VERSION "\",\"board\":\"" BOARD_ID "\",\"mac\":\"" + macHex() + "\",\"name\":\"" + jsonEsc(deviceId()) + "\",\"rooms\":[";
  bool first = true;
  for (uint8_t r = 1; r <= MAX_ROOMS; r++) {
    if (!Rooms::exists(r)) continue;
    out += first ? "" : ",";
    out += "{\"room\":" + String(r) + ",\"name\":\"" + jsonEsc(Rooms::name(r)) + "\"}";
    first = false;
  }
  out += "],\"ch\":[";
  first = true;
  char buf[400];
  for (int i = 0; i < MAX_CH; i++) {
    if (!channelConfigured(i)) continue;
    const Shutter &s = sh[i];
    snprintf(buf, sizeof(buf),
             "%s{\"ch\":%d,\"en\":%d,\"name\":\"%s\",\"proto\":%d,\"pair\":%d,\"id\":\"%06X\",\"code\":%u,\"state\":%d,\"room\":%u,\"grp\":%d,\"pe\":%d,\"dm\":%u,\"um\":%u}",
             first ? "" : ",", i, s.en ? 1 : 0, jsonEsc(s.name).c_str(), s.proto, s.pair, (unsigned)s.id, s.code, s.state, s.room, s.grp ? 1 : 0, s.posEn ? 1 : 0,
             (unsigned)s.downMs, (unsigned)s.upMs);
    out += buf;
    first = false;
  }
  out += "]}";
  reply(200, "application/json", out);
}

bool restoreBusy() {
  if (seq.kind == SQ_NONE && qTail == qHead) return false;
  reply(409, "text/plain", "busy, try again");
  return true;
}

void handleRestoreBegin() {
  if (restoreBusy()) return;
  cal = Calib();
  for (int i = 0; i < MAX_CH; i++) {
    bool had = sh[i].en;
    Shutter &s = sh[i];
    s = Shutter();
    s.id = freshRemoteId(i);
    s.name = defaultName(i);
    travel[i] = Travel();
    saveShutter(i, true);
    if (had && mqtt.connected()) {
      mqtt.publish(stateTopic(i).c_str(), "", true);
      publishDiscovery(i);
    }
  }
  for (uint8_t r = 1; r <= MAX_ROOMS; r++)
    if (Rooms::exists(r)) Rooms::setName(r, "");
  logf("restore from Home Assistant started");
  reply(200, "text/plain", "OK");
}

void handleRestoreRoom() {
  long r = reqArg("room").toInt();
  String n = clean(reqArg("name"), ROOM_NAME_LEN);
  n.trim();
  if (r < 1 || r > MAX_ROOMS || !n.length()) return reply(400, "text/plain", "bad room");
  Rooms::setName(r, n);
  reply(200, "text/plain", "OK");
}

void handleRestoreCh() {
  if (restoreBusy()) return;
  int ch = reqArg("ch").toInt();
  if (ch < 0 || ch >= MAX_CH || !reqArg("ch").length()) return reply(400, "text/plain", "bad channel");
  Shutter &s = sh[ch];
  s.en = reqArg("en") == "1";
  s.name = clean(reqArg("name"), 64);
  if (!s.name.length()) s.name = defaultName(ch);
  s.proto = reqArg("proto") == "1" ? 1 : 0;
  s.pair = reqArg("pair") == "1" ? 1 : 0;
  s.id = strtoul(reqArg("id").c_str(), nullptr, 16) & 0xFFFFFF;
  if (!s.id) s.id = freshRemoteId(ch);
  s.code = (uint16_t)strtoul(reqArg("code").c_str(), nullptr, 10);
  long st = reqArg("state").toInt();
  s.state = st < -1 || st > 100 ? -1 : st;
  long r = reqArg("room").toInt();
  s.room = Rooms::exists(r) ? r : 0;
  s.grp = s.room && reqArg("grp") == "1";
  s.posEn = reqArg("pe") == "1";
  uint32_t dm = strtoul(reqArg("dm").c_str(), nullptr, 10), um = strtoul(reqArg("um").c_str(), nullptr, 10);
  s.downMs = dm >= CAL_MIN_MS && dm <= CAL_MAX_MS ? dm : 0;
  s.upMs = um >= CAL_MIN_MS && um <= CAL_MAX_MS ? um : 0;
  travel[ch] = Travel();
  saveShutter(ch, true);
  reply(200, "text/plain", "OK");
}

void handleRestoreEnd() {
  int n = 0;
  for (int i = 0; i < MAX_CH; i++) {
    if (!sh[i].en) continue;
    n++;
    if (mqtt.connected()) {
      publishDiscovery(i);
      publishState(i);
    }
  }
  logf("restore from Home Assistant finished, %d channels enabled", n);
  reply(200, "text/plain", "OK");
}


void handleUnpair() {
  int ch = server.arg("ch").toInt();
  if (ch < 0 || ch >= MAX_CH) return respond(400, "text/plain", "bad channel");
  if (!radioOk) return respond(400, "text/plain", "CC1101 not found");
  if (!startUnpair(ch)) return respond(409, "text/plain", "busy");
  respond(200, "text/plain", "OK");
}

void handleDelete() {
  int ch = server.arg("ch").toInt();
  if (ch < 0 || ch >= MAX_CH) return respond(400, "text/plain", "bad channel");
  if (seq.kind != SQ_NONE && seq.ch == ch) return respond(409, "text/plain", "busy");
  wipeChannel(ch);
  respond(200, "text/plain", "OK");
}

void handleSeq() {
  String j = "{\"active\":" + String(seq.kind != SQ_NONE ? 1 : 0);
  if (seq.kind != SQ_NONE) {
    uint32_t total = seqTotalMs(), el = millis() - seq.start;
    j += ",\"ch\":" + String(seq.ch) + ",\"left\":" + String(el >= total ? 0 : (total - el + 999) / 1000);
  }
  respond(200, "application/json", j + "}");
}

void handleRadio() {
  respond(200, "application/json", String("{\"ok\":") + (radioOk ? 1 : 0) + ",\"ver\":" + radioVer + "}");
}

void handleNet() {
  String j = "{\"board\":\"" BOARD_ID "\",";
#ifdef BOARD_WT32_ETH01
  j += "\"eth\":{\"link\":" + String(ETH.linkUp() ? 1 : 0) + ",\"up\":" + (ethUp ? 1 : 0) + ",\"ip\":\"" + (ethUp ? ETH.localIP().toString() : String("")) +
       "\",\"speed\":" + (ETH.linkUp() ? ETH.linkSpeed() : 0) + ",\"full\":" + (ETH.fullDuplex() ? 1 : 0) + "},";
#endif
  bool sta = WiFi.status() == WL_CONNECTED;
  j += "\"wifi\":{\"up\":" + String(sta ? 1 : 0) + ",\"ssid\":\"" + (sta ? jsonEsc(WiFi.SSID()) : String("")) + "\",\"ip\":\"" +
       (sta ? WiFi.localIP().toString() : String("")) + "\",\"rssi\":" + (sta ? WiFi.RSSI() : 0) + "},";
  j += "\"ap\":" + String(apOn ? 1 : 0) + ",\"ip\":\"" + netIP().toString() + "\"}";
  respond(200, "application/json", j);
}

void radioCheck() {
  if (seq.kind != SQ_NONE || millis() - lastRadioCheck < 3000) return;
  lastRadioCheck = millis();
  uint8_t v = Radio::chipVersion();
  if (v && !radioOk) {
    radioOk = Radio::begin(cfg.pSck, cfg.pMiso, cfg.pMosi, cfg.pCs, cfg.pGdo0, cfg.freq, cfg.freqAok);
    if (radioOk) logf("CC1101 connected (version 0x%02X)", v);
    else logf("CC1101 answered (version 0x%02X) but begin() failed", v);
  } else if (!v && radioOk) {
    radioOk = false;
    logf("CC1101 lost");
  }
  radioVer = radioOk ? v : 0;
}

String macHex() {
  String mac = WiFi.macAddress();
  mac.replace(":", "");
  mac.toLowerCase();
  return mac;
}

void handleInfo() {
  String j = "{\"model\":\"" BOARD_MODEL "\",\"board\":\"" BOARD_ID "\",\"fw\":\"" FW_VERSION "\",\"mac\":\"" + macHex() + "\",\"name\":\"" + jsonEsc(deviceId()) + "\",\"pw_set\":" + (cfg.pwSet ? 1 : 0) + ",\"proto\":" + API_PROTO + "}";
  respond(200, "application/json", j);
}

static bool channelConfigured(int i) {
  const Shutter &s = sh[i];
  return s.en || s.code != 1 || s.state != -1 || s.room || s.posEn || s.downMs || s.upMs || s.name != defaultName(i);
}

void handleState() {
  String out;
  out.reserve(512);
  char buf[480];
  snprintf(buf, sizeof(buf), "{\"radio\":%d,\"rssi\":%d,\"ip\":\"%s\",\"ap\":%d,\"web\":%d,\"ch\":[", radioOk ? 1 : 0,
           WiFi.status() == WL_CONNECTED ? (int)WiFi.RSSI() : 0, netIP().toString().c_str(), apOn ? 1 : 0, cfg.webOn ? 1 : 0);
  out += buf;
  for (int pass = 0; pass < 2; pass++) {
    if (pass) out += "],\"off\":[";
    bool first = true;
    for (int i = 0; i < MAX_CH; i++) {
      const Shutter &s = sh[i];
      if (pass == 0 ? !s.en : (s.en || !channelConfigured(i))) continue;
      snprintf(buf, sizeof(buf),
               "%s{\"ch\":%d,\"name\":\"%s\",\"label\":\"%s\",\"room\":\"%s\",\"grp\":%d,\"proto\":%d,\"state\":%d,\"id\":\"%06X\",\"code\":%u,"
               "\"pe\":%d,\"pos\":%d,\"mv\":%d}",
               first ? "" : ",", i, jsonEsc(fullName(i)).c_str(), jsonEsc(s.name).c_str(), jsonEsc(Rooms::name(s.room)).c_str(), s.grp ? 1 : 0, s.proto,
               s.state, (unsigned)s.id, s.code, s.posEn ? 1 : 0, posReady(i) ? 1 : 0, travel[i].dir);
      out += buf;
      first = false;
    }
  }
  out += "]}";
  reply(200, "application/json", out);
}

void handleRoomsGet() {
  String j = "[";
  for (uint8_t r = 1; r <= MAX_ROOMS; r++) {
    if (!Rooms::exists(r)) continue;
    if (j.length() > 1) j += ',';
    j += "{\"room\":" + String(r) + ",\"name\":\"" + jsonEsc(Rooms::name(r)) + "\"}";
  }
  respond(200, "application/json", j + "]");
}

static void republishRoom(uint8_t r) {
  if (!mqtt.connected()) return;
  for (int i = 0; i < MAX_CH; i++)
    if (sh[i].room == r) publishDiscovery(i);
}

void handleRoomSave() {
  String n = clean(server.arg("name"), ROOM_NAME_LEN);
  n.trim();
  if (!n.length()) return respond(400, "text/plain", "Room name is empty");
  long r = server.arg("room").toInt();
  if (r == 0) {
    r = Rooms::freeSlot();
    if (!r) return respond(409, "text/plain", "All " + String(MAX_ROOMS) + " rooms are used");
  } else if (!Rooms::exists(r)) {
    return respond(404, "text/plain", "No such room");
  }
  Rooms::setName(r, n);
  logf("room %ld: %s", r, n.c_str());
  republishRoom(r);
  respond(200, "application/json", "{\"room\":" + String(r) + "}");
}

void handleRoomDelete() {
  long r = server.arg("room").toInt();
  if (!Rooms::exists(r)) return respond(404, "text/plain", "No such room");
  for (int i = 0; i < MAX_CH; i++) {
    if (sh[i].room != r) continue;
    sh[i].room = 0;
    sh[i].grp = false;
    saveShutter(i, true);
    if (mqtt.connected()) publishDiscovery(i);
  }
  logf("room %ld (%s) deleted", r, Rooms::name(r).c_str());
  Rooms::setName(r, "");
  respond(200, "text/plain", "OK");
}

void handleRoomPos() {
  long r = server.arg("room").toInt();
  if (!Rooms::exists(r)) return respond(404, "text/plain", "No such room");
  long p = server.arg("pos").toInt();
  if (!server.arg("pos").length() || p < 0 || p > 100) return respond(400, "text/plain", "bad position");
  uint8_t chans[MAX_CH];
  int n = 0;
  for (int i = 0; i < MAX_CH; i++) {
    if (sh[i].room == r && !sh[i].grp && posReady(i)) chans[n++] = i;
  }
  if (!n) return respond(409, "text/plain", "no shutter in this room has position");
  int free = (qTail + QUEUE_LEN - qHead - 1) % QUEUE_LEN;
  if (n > free) return respond(503, "text/plain", "busy, try again");
  for (int k = 0; k < n; k++) enqueue(chans[k], C_POS, p);
  logf("room %ld (%s): position %ld%% closed on %d shutters", r, Rooms::name(r).c_str(), p, n);
  respond(200, "text/plain", "OK");
}

void startAp(uint32_t until);
void stopAp();

void handleReboot() {
  logf("restart requested from Home Assistant");
  reply(200, "text/plain", "OK");
  rebootAt = millis() + 1500;
}

void openApWindow(const char *from) {
  if (apOn) {
    apUntil = millis() + WINDOW_MS;
    apMaxMs = max<uint32_t>(AP_MAX_MS, millis() - apStarted + WINDOW_MS);
    logf("access point extended for 20 min from %s", from);
  } else {
    startAp(millis() + WINDOW_MS);
  }
  apTimed = true;
}

void handleAp() {
  if (reqArg("on") == "0") {
    if (apOn) logf("access point turned off from Home Assistant");
    stopAp();
  } else {
    openApWindow("Home Assistant");
  }
  reply(200, "text/plain", "OK");
}

void handleWeb() {
  bool on = reqArg("on") != "0";
  if (on != cfg.webOn) {
    cfg.webOn = on;
    saveConfig();
    logf("web interface turned %s from Home Assistant", on ? "on" : "off");
  }
  if (!on) {
    for (WebSession &x : sessions) x.clear();
    setupFrom = webSeen = millis() - WINDOW_MS;
  }
  reply(200, "text/plain", "OK");
}

void handleHaLink() {
  if (cfg.link != 0) return reply(403, "text/plain", HA_OFF);
  reply(200, "text/plain", "OK");
}

void handleLog() {
  String out;
  xSemaphoreTake(logLock, portMAX_DELAY);
  uint32_t n = min<uint32_t>(logCount, LOG_LINES);
  out.reserve(n * 80);
  for (uint32_t i = logCount - n; i < logCount; i++) {
    out += logBuf[i % LOG_LINES];
    out += '\n';
  }
  xSemaphoreGive(logLock);
  respond(200, "text/plain", out);
}

void setupWeb() {
  static const char *hdrs[] = {"Cookie", "Authorization", "X-Seq", "X-Sig"};
  server.collectHeaders(hdrs, 4);

  openRoute(
      "/login.html", HTTP_GET,
      []() {
        if (!cfg.pwSet) return redirect("/setpw.html");
        sendPage(PAGE_LOGIN);
      },
      true);
  openRoute("/auth.js", HTTP_GET, []() { server.send_P(200, "application/javascript", AUTH_JS); }, true);
  openRoute("/api/login", HTTP_POST, handleLogin, true);
  openRoute("/api/auth/challenge", HTTP_GET, handleChallenge);
  openRoute("/api/auth/token", HTTP_POST, handleToken);
  route("/setpw.html", HTTP_GET, []() { sendPage(PAGE_SETPW); });
  route("/api/setpw", HTTP_POST, handleSetPw);

  route("/", HTTP_GET, []() { sendPage(PAGE_HOME); });
  route("/index.html", HTTP_GET, []() { sendPage(PAGE_HOME); });
  route("/system.html", HTTP_GET, []() { sendPage(PAGE_SYSTEM); });
  route("/shutter.html", HTTP_GET, []() { sendPage(PAGE_SHUTTER); });
  route("/log.html", HTTP_GET, []() { sendPage(PAGE_LOG); });
  route("/api/config", HTTP_GET, handleConfigGet);
  route("/api/config", HTTP_POST, handleConfigPost);
  route("/api/scan/start", HTTP_POST, handleScanStart);
  route("/api/scan", HTTP_GET, handleScanGet);
  route("/api/shutters", HTTP_GET, handleShuttersGet);
  route("/api/shutter/save", HTTP_POST, handleShutterSave);
  route("/api/shutter/cmd", HTTP_POST, handleShutterCmd, true);
  route("/api/shutter/unpair", HTTP_POST, handleUnpair);
  route("/api/shutter/delete", HTTP_POST, handleDelete);
  route("/api/shutter/pos", HTTP_POST, handleShutterPos, true);
  route("/api/shutter/calib", HTTP_POST, handleCalib);
  route("/api/backup", HTTP_GET, handleBackup, true);
  route("/api/restore/begin", HTTP_POST, handleRestoreBegin, true);
  route("/api/restore/room", HTTP_POST, handleRestoreRoom, true);
  route("/api/restore/ch", HTTP_POST, handleRestoreCh, true);
  route("/api/restore/end", HTTP_POST, handleRestoreEnd, true);
  route("/api/rooms", HTTP_GET, handleRoomsGet);
  route("/api/room/save", HTTP_POST, handleRoomSave);
  route("/api/room/delete", HTTP_POST, handleRoomDelete);
  route("/api/room/pos", HTTP_POST, handleRoomPos);
  route("/api/seq", HTTP_GET, handleSeq);
  route("/api/log", HTTP_GET, handleLog);
  route("/api/radio", HTTP_GET, handleRadio);
  route("/api/net", HTTP_GET, handleNet);
  openRoute("/api/info", HTTP_GET, handleInfo);
  route("/api/state", HTTP_GET, handleState, true);
  route("/api/ha/link", HTTP_POST, handleHaLink, true);
  route("/api/reboot", HTTP_POST, handleReboot, true);
  route("/api/ap", HTTP_POST, handleAp, true);
  route("/api/web", HTTP_POST, handleWeb, true);
  server.on(
      "/update", HTTP_POST,
      []() {
        bool ok = otaByTicket || authed();
        otaByTicket = false;
        if (!hostOk() || !ok) return respond(401, "text/plain", "login required");
        server.sendHeader("Connection", "close");
        bool written = !otaError && !Update.hasError();
        respond(200, "text/plain", written ? "OK, rebooting" : otaError ? otaError : "FAIL");
        if (written) rebootAt = millis() + 1000;
      },
      []() {
        static const char *FAIL = "FAIL";
        HTTPUpload &u = server.upload();
        if (u.status == UPLOAD_FILE_START) otaByTicket = hostOk() && ticketOk();
        if (!hostOk() || !(otaByTicket || authed())) return;
        if (u.status == UPLOAD_FILE_START) {
          otaError = nullptr;
          logf("OTA start: %s", u.filename.c_str());
          String fn = u.filename;
          fn.toLowerCase();
          bool wifiFile = fn.indexOf("-wifi") >= 0, ethFile = fn.indexOf("-ethernet") >= 0;
          if (fn.startsWith("shutters-dongle-") && (wifiFile || ethFile) && !fn.endsWith("-" BOARD_FILE ".bin")) {
            logf("OTA refused: %s is not for %s", u.filename.c_str(), BOARD_ID);
            otaError = "FAIL: this firmware is for another board (the " BOARD_FILE " file is needed)";
          } else if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
            logf("OTA begin failed: %s", Update.errorString());
            otaError = FAIL;
          } else {
            fwVerifier.begin();
          }
        } else if (otaError) {
          return;
        } else if (u.status == UPLOAD_FILE_WRITE) {
          fwVerifier.feed(u.buf, u.currentSize);
          if (Update.write(u.buf, u.currentSize) != u.currentSize) {
            logf("OTA write failed: %s", Update.errorString());
            Update.abort();
            fwVerifier.reset();
            otaError = FAIL;
          }
        } else if (u.status == UPLOAD_FILE_END) {
          if (!fwVerifier.finish()) {
            logf("OTA refused: firmware signature missing or wrong");
            Update.abort();
            otaError = "FAIL: this firmware is not signed with the Shutters Dongle release key";
          } else if (Update.end(true)) {
            logf("OTA done, %u bytes, signature OK", (unsigned)u.totalSize);
          } else {
            logf("OTA failed: %s", Update.errorString());
            Update.abort();
            otaError = FAIL;
          }
        } else if (u.status == UPLOAD_FILE_ABORTED) {
          otaByTicket = false;
          logf("OTA aborted");
          Update.abort();
          fwVerifier.reset();
          otaError = FAIL;
        }
      });
  server.onNotFound([]() {
    if (viaAp()) {
      redirect("http://192.168.4.1/");
    } else {
      respond(404, "text/plain", "not found");
    }
  });
  server.begin();
  server.noDelay();
}

void startAp(uint32_t until) {
  if (apOn) return;
  WiFi.mode(WIFI_AP_STA);
  WiFi.setSleep(false);
  String apName = deviceId();
  WiFi.softAP(apName.c_str(), cfg.apPass.c_str());
  dns.start(53, "*", WiFi.softAPIP());
  apOn = true;
  apUntil = until;
  apStarted = millis();
  apGraceAt = 0;
  apMaxMs = max<uint32_t>(AP_MAX_MS, until ? until - apStarted : 0);
  ledSet(true);
  if (until) logf("access point \"%s\" on at %s (%u min)", apName.c_str(), WiFi.softAPIP().toString().c_str(), (unsigned)((until - apStarted) / 60000));
  else logf("access point \"%s\" on at %s", apName.c_str(), WiFi.softAPIP().toString().c_str());
}

void stopAp() {
  if (!apOn) return;
  apTimed = false;
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  apOn = false;
  ledSet(false);
  logf("access point off");
}

bool staticAddr(IPAddress &ip, IPAddress &mask, IPAddress &gw) {
  return !cfg.dhcp && ip.fromString(cfg.ip) && mask.fromString(cfg.mask) && gw.fromString(cfg.gw);
}

void beginJoin(int pick) {
  WiFi.config(INADDR_NONE, INADDR_NONE, INADDR_NONE);
  IPAddress ip, mask, gw;
  if (pick == 1 && staticAddr(ip, mask, gw)) WiFi.config(ip, gw, mask, gw);
  const String &ss = pick == 1 ? cfg.ssid : cfg.ssid2;
  const String &pw = pick == 1 ? cfg.pass : cfg.pass2;
  WiFi.begin(ss.c_str(), pw.c_str());
  logf("connecting to \"%s\"", ss.c_str());
}

bool wifiPicking = false;
uint32_t wifiPickStart = 0;

void connectBest() {
  bool h1 = cfg.ssid.length(), h2 = cfg.ssid2.length();
  if (!h1 && !h2) return;
  if (h1 && h2) {
    if (WiFi.softAPgetStationNum() == 0) {
      WiFi.scanDelete();
      WiFi.scanNetworks(true, false, false, 300);
      wifiPicking = true;
      wifiPickStart = millis();
      return;
    }
    altToggle = !altToggle;
    beginJoin(altToggle ? 2 : 1);
    return;
  }
  beginJoin(h1 ? 1 : 2);
}

void connectBestPoll() {
  if (!wifiPicking) return;
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) {
    if (millis() - wifiPickStart > 6000) {
      WiFi.scanDelete();
      wifiPicking = false;
      altToggle = !altToggle;
      beginJoin(altToggle ? 2 : 1);
    }
    return;
  }
  wifiPicking = false;
  int r1 = -999, r2 = -999;
  for (int i = 0; i < n; i++) {
    String ss = WiFi.SSID(i);
    int r = WiFi.RSSI(i);
    if (ss == cfg.ssid && r > r1) r1 = r;
    if (ss == cfg.ssid2 && r > r2) r2 = r;
  }
  WiFi.scanDelete();
  int pick;
  if (r1 == -999 && r2 == -999) {
    altToggle = !altToggle;
    pick = altToggle ? 2 : 1;
  } else {
    pick = r2 > r1 ? 2 : 1;
  }
  logf("signal: \"%s\" %d dBm, \"%s\" %d dBm", cfg.ssid.c_str(), r1, cfg.ssid2.c_str(), r2);
  beginJoin(pick);
}

void setupWifi() {
#if HAS_LED
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  pinMode(BOOT_PIN, INPUT_PULLUP);
#endif
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setHostname(deviceId().c_str());
#ifdef BOARD_WT32_ETH01
  setupEth();
  lastAttempt = millis() - 15000 + 8000;
  return;
#endif
  if (!cfg.ssid.length() && !cfg.ssid2.length()) {
    startAp(0);
  } else {
    connectBest();
    lastAttempt = millis();
  }
}

void startMdns() {
  MDNS.end();
  if (cfg.link != 0) return;
  MDNS.begin(deviceId().c_str());
  MDNS.addService("http", "tcp", 80);
  MDNS.addService("shuttersdongle", "tcp", 80);
  MDNS.addServiceTxt("shuttersdongle", "tcp", "mac", macHex());
}

#ifdef BOARD_WT32_ETH01
void onEthEvent(arduino_event_id_t ev) {
  switch (ev) {
    case ARDUINO_EVENT_ETH_START: ETH.setHostname(deviceId().c_str()); break;
    case ARDUINO_EVENT_ETH_GOT_IP: ethHasIp = true; break;
    case ARDUINO_EVENT_ETH_DISCONNECTED:
    case ARDUINO_EVENT_ETH_STOP: ethHasIp = false; break;
    default: break;
  }
}

void setupEth() {
  WiFi.onEvent(onEthEvent);
  if (!ETH.begin(ETH_ADDR, ETH_POWER_PIN, ETH_MDC_PIN, ETH_MDIO_PIN, ETH_PHY_LAN8720, ETH_CLOCK_GPIO0_IN)) {
    logf("Ethernet: LAN8720 not found");
    return;
  }
  IPAddress ip, mask, gw;
  if (staticAddr(ip, mask, gw)) ETH.config(ip, gw, mask, gw);
}

void ethLoop() {
  bool up = ethHasIp && ETH.linkUp();
  if (up == ethUp) return;
  ethUp = up;
  if (up) {
    logf("Ethernet up: IP %s, %u Mbit/s%s", ETH.localIP().toString().c_str(), (unsigned)ETH.linkSpeed(), ETH.fullDuplex() ? " full duplex" : "");
    if (wifiPicking) {
      WiFi.scanDelete();
      wifiPicking = false;
    }
    if (WiFi.status() == WL_CONNECTED) logf("Wi-Fi off, Ethernet is used");
    WiFi.disconnect();
    staUp = false;
    startMdns();
  } else {
    lastAttempt = millis() - 15000;
    logf("Ethernet lost%s", (cfg.ssid.length() || cfg.ssid2.length()) ? ", trying Wi-Fi" : "");
    MDNS.end();
  }
}
#endif

void wifiLoop() {
#ifdef BOARD_WT32_ETH01
  ethLoop();
#endif
  connectBestPoll();
  bool conn = WiFi.status() == WL_CONNECTED;
  if (conn && !staUp) {
    staUp = true;
    logf("WiFi up: %s, IP %s, %d dBm", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str(), WiFi.RSSI());
    startMdns();
  } else if (!conn && staUp) {
    staUp = false;
    lastAttempt = millis() - 15000;
    logf("WiFi lost");
  }

  if (conn || ethUp) {
    if (!apOn) return;
    if (apTimed) {
      if ((int32_t)(millis() - apUntil) >= 0 && WiFi.softAPgetStationNum() == 0) {
        apTimed = false;
        stopAp();
      }
      return;
    }
    if (WiFi.softAPgetStationNum() == 0) {
      stopAp();
    } else if (!apGraceAt) {
      apGraceAt = millis();
    } else if (millis() - apGraceAt >= AP_GRACE_MS) {
      logf("%s is back, closing the access point", ethUp ? "Ethernet" : "WiFi");
      stopAp();
    }
    return;
  }
  apGraceAt = 0;

  if ((cfg.ssid.length() || cfg.ssid2.length()) && (int32_t)(millis() - lastAttempt) > 15000) {
    lastAttempt = millis();
    connectBest();
  }

  bool configured = cfg.ssid.length() || cfg.ssid2.length();
  if (!apOn) {
    if (!configured && millis() > 10000) startAp(0);
  } else if ((apUntil && (int32_t)(millis() - apUntil) >= 0 && WiFi.softAPgetStationNum() == 0) || (configured && millis() - apStarted >= apMaxMs)) {
    stopAp();
  }
}

void serviceButton() {
#if HAS_LED
  static uint32_t holdStart = 0;
  if (digitalRead(BOOT_PIN) == LOW) {
    if (!holdStart) holdStart = millis();
    if (millis() - holdStart < 10000) return;
    logf("BOOT held: resetting Wi-Fi and password");
    prefs.begin("cfg", false);
    prefs.remove("ssid");
    prefs.remove("pass");
    prefs.remove("ssid2");
    prefs.remove("pass2");
    prefs.remove("apass");
    prefs.remove("pwset");
    prefs.remove("akey");
    prefs.remove("p_sck");
    prefs.remove("p_miso");
    prefs.remove("p_mosi");
    prefs.remove("p_cs");
    prefs.remove("p_gdo0");
    prefs.end();
    while (digitalRead(BOOT_PIN) == LOW) {
      ledSet(!digitalRead(LED_PIN));
      delay(100);
    }
    ESP.restart();
  } else {
    if (holdStart && millis() - holdStart >= 50) {
      setupFrom = millis();
      openApWindow("the BOOT button");
    }
    holdStart = 0;
  }
#endif
}

#define RADIO_TASK_STACK 8192
#define RADIO_TASK_PRIO 2
#define RADIO_TASK_TICK_MS 5

void radioTask(void *) {
  for (;;) {
    lockState();
    if (seq.kind == SQ_NONE) {
      while (qTail != qHead) {
        Job j = queue[qTail];
        qTail = (qTail + 1) % QUEUE_LEN;
        execute(j.ch, j.cmd, j.arg);
      }
      positionLoop();
    }
    unlockState();
    vTaskDelay(pdMS_TO_TICKS(RADIO_TASK_TICK_MS));
  }
}

void setup() {
  logLock = xSemaphoreCreateMutex();
  stateLock = xSemaphoreCreateRecursiveMutex();
  Serial.begin(115200);
  delay(200);
  loadConfig();
  Rooms::load();
  loadShutters();
  radioOk = Radio::begin(cfg.pSck, cfg.pMiso, cfg.pMosi, cfg.pCs, cfg.pGdo0, cfg.freq, cfg.freqAok);
  radioVer = radioOk ? Radio::chipVersion() : 0;
  logf("Shutters dongle %s, CC1101 %s @ %.2f MHz", FW_VERSION, radioOk ? "OK" : "NOT FOUND", cfg.freq);
  setupWifi();
  ensureAuthKey();
  mqtt.setBufferSize(1024);
  mqtt.setKeepAlive(30);
  mqtt.setCallback(onMqtt);
  setupWeb();
  xTaskCreatePinnedToCore(radioTask, "radio", RADIO_TASK_STACK, nullptr, RADIO_TASK_PRIO, &radioTaskHandle, ARDUINO_RUNNING_CORE);
}

void loop() {
  if (apOn) dns.processNextRequest();
  server.dropIdleClient();
  server.handleClient();
  mqttLoop();
  flushStates();
  lockState();
  seqLoop();
  radioCheck();
  unlockState();
  if (rebootAt && (int32_t)(millis() - rebootAt) >= 0) ESP.restart();
  wifiLoop();
  serviceButton();
}
