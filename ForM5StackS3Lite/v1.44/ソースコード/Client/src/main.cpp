/*=============================================================================*
 * Wifi_Rig_CW クライアント  M5Stack ATOM S3 Lite 版  Ver1.44
 * USB モード : USB MIDI で iPhone / iPad / Android の Wifi_Rig_CTRL (v5.02 以降) とつなぐ
 * Wi-Fi モード: Wifi_Rig_CW Server へ直接つなぐ (Ver1.43 と同じ)
 * LED: USB=オレンジ点滅(アプリ待ち) → 薄い青(使える) → 明るい青(キー ON) / Wi-Fi=プロファイルの色
 *
 * Ver1.44: USB 接続を USB MIDI に変更。iPhone / iPad も USB でつながる。
 *          USB シリアル(CDC)・USB-NCM・BLE は廃止 (必要なら Ver1.43 を使う)
 *
 * Copyright (C) 2025- JI1ORE
 *=============================================================================*/
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <ESPmDNS.h>
#include <Adafruit_NeoPixel.h>
#include "esp_wifi.h"
#include <EEPROM.h>
#include "M5Unified.h"

#define USB_PRODUCT "Wifi_Rig_CW S3"
static void onLinkPacket(const uint8_t *p, int n);
// ---- USB MIDI (iPhone / iPad / Android 共通) ----------------------------------
#include "USB.h"
#include "USBMIDI.h"
#include "tusb.h"
#include "wrc_link.h"
static USBMIDI midi;
static WrcLink wrc;
static inline int64_t nowMs64() { return esp_timer_get_time() / 1000; }

// 設定番号 5 = キーヤーの種類 (アプリの画面に表示される)
#define LINK_PID_KEY_MODE 5
#define LINK_KEY_MODE     1     // 縦振れ電鍵

static bool midiTx(const uint8_t ev[4]) {
  if (!tud_midi_mounted()) return false;
  midiEventPacket_t p = {ev[0], ev[1], ev[2], ev[3]};
  return midi.writePacket(&p);
}
static void midiWait() { delay(1); }

static void beginMidi() {
  wrc.txEvent  = midiTx;
  wrc.waitTx   = midiWait;
  wrc.onPacket = onLinkPacket;
  USB.productName(USB_PRODUCT);
  USB.manufacturerName("JI1ORE");
  midi.begin();
  USB.begin();
}

/** 受信と時刻合わせ。アプリとつながっていれば true */
static bool pollMidi() {
  static bool was = false;
  midiEventPacket_t p;
  while (midi.readPacket(&p)) {
    const uint8_t ev[4] = {p.header, p.byte1, p.byte2, p.byte3};
    wrc.rxEvent(ev, nowMs64());
  }
  if (!tud_midi_mounted()) { wrc.reset(); was = false; return false; }
  int64_t now = nowMs64();
  wrc.tick(now);
  bool a = wrc.alive(now);
  if (a && !was) wrc.sendSetting(LINK_PID_KEY_MODE, LINK_KEY_MODE);
  was = a;
  return a;
}

// ---- EEPROM -----------------------------------------------------------------
#define EEPROM_ADDR_PROFILE_INDEX  0
#define EEPROM_ADDR_USB_MODE       1
// 2, 3 は Ver1.43 までの NCM / BLE の選択 (未使用)
#define EEPROM_ADDR_PROFILE_BASE  16
#define MAX_WIFI_PROFILES          5
#define EEPROM_SIZE (sizeof(WiFiProfileEEPROM) * MAX_WIFI_PROFILES + sizeof(SystemSettingsEEPROM) + 16)
#define EEPROM_ADDR_SETTINGS (EEPROM_ADDR_PROFILE_BASE + sizeof(WiFiProfileEEPROM) * MAX_WIFI_PROFILES)

#define MAX_SSID_LEN     32
#define MAX_PASS_LEN     64
#define MAX_HOSTNAME_LEN 32
#define PROFILE_MAGIC    0xA5

struct __attribute__((packed)) WiFiProfileEEPROM {
  uint8_t magic;
  char    ssid[MAX_SSID_LEN];
  char    password[MAX_PASS_LEN];
  uint8_t localIP[4];
  uint8_t gateway[4];
  uint8_t subnet[4];
  uint8_t serverIP[4];
  bool    isApMode;
  bool    hasIP;
  uint8_t colorId;
  char    hostname[MAX_HOSTNAME_LEN];
  char    serverhostname[MAX_HOSTNAME_LEN];
};

struct __attribute__((packed)) SystemSettingsEEPROM {
  uint8_t       magic;
  int           keyRepeatCount;
  int           sampleSendDupCnt;
  int           sampleIntervalMs;
  int           sampleSendAmnt;
  unsigned long debounceUs;
};

// ---- ピン定義 (ATOM S3 Lite) ------------------------------------------------
const int KEY_PIN        = 6;
const int LED_PIN        = 35;
const int BUTTON_PIN     = 41;
const int SD_SPI_CS_PIN  = -1;   // SD カードなし
#define MBTN_PIN 38
#define DATA_PIN  2
#define NUMPIXELS 1
#define ESP_INTR_FLAG_DEFAULT 0

// ---- 色設定 ------------------------------------------------------------------
struct ColorProfile { const char *name; uint8_t r, g, b; };
static ColorProfile MagentaProfile = {"Magenta", 255,   0, 255};
static ColorProfile OrangeProfile  = {"Orange",  255, 165,   0};
static ColorProfile yellowProfile  = {"Yellow",  255, 255,   0};
static ColorProfile cyanProfile    = {"Cyan",      0, 255, 255};
static ColorProfile RedProfile     = {"Red",     255,   0,   0};
static ColorProfile BlueProfile    = {"Blue",      0,   0, 255};
static ColorProfile GreenProfile   = {"Green",     0, 255,   0};
static ColorProfile WhiteProfile   = {"White",   255, 255, 255};

// ---- WiFi プロファイル -------------------------------------------------------
struct WiFiProfile {
  const char *ssid;
  const char *password;
  IPAddress   localIP, gateway, subnet, serverIP;
  bool        isApMode;
  bool        hasIP;
  ColorProfile *color;
  const char *hostname;
  const char *serverhostname;
};

static WiFiProfile wifiProfiles[MAX_WIFI_PROFILES];
static int profileCount = 0;

static WiFiProfile fallbackProfile = {
  "RemoteKeyer-AP", "password123",
  IPAddress(192,168,4,2), IPAddress(192,168,4,1), IPAddress(255,255,255,0), IPAddress(192,168,4,1),
  true, false, &cyanProfile, "RKCLIENT01", "RKSERVER01"
};
static const bool fallbackUsbMode = true;   // Ver1.44: 初めて書き込んだ時は USB モード

static IPAddress serverIP;

// ---- UDP --------------------------------------------------------------------
#define LOCAL_PORT  8888
#define SERVER_PORT 8888
static WiFiUDP Udp;

// ---- LED --------------------------------------------------------------------
static Adafruit_NeoPixel pixels(NUMPIXELS, LED_PIN, NEO_GRB + NEO_KHZ800);
static Adafruit_NeoPixel pixelData(1, DATA_PIN, NEO_GRB + NEO_KHZ800);

// ---- 動作パラメータ ----------------------------------------------------------
static unsigned long MAX_ON_DURATION    = 3000;
static const int     PING_INTERVAL      = 5000;
static const int     ReCal_RTT          = 5000;
static int           keyRepeatCount     = 10;
static int           SAMPLE_SEND_DUP_CNT = 1;
static int           SAMPLE_INTERVAL_MS  = 10;
static int           SAMPLE_SEND_AMNT    = 8;
static unsigned long DEBOUNCE_US         = 5000;
static const int     HOSTNAME_RESTIME    = 30;

static const int RTT_THRESH_1 = 5,  RTT_THRESH_2 = 10,  RTT_THRESH_3 = 25;
static const int RTT_THRESH_4 = 50, RTT_THRESH_5 = 75,  RTT_THRESH_6 = 100, RTT_THRESH_7 = 200;
static const int DELAY_VERY_LOW=100, DELAY_LOW=100, DELAY_MID=100, DELAY_HIGH=100;
static const int DELAY_VERY_HIGH=150, DELAY_VERY2_HIGH=150, DELAY_VERY3_HIGH=250, DELAY_MAX=500;

static const unsigned long BLINK_INTERVAL_WIFI = 1000;
static const unsigned long BLINK_INTERVAL_SYNC =  300;
static unsigned long blinkInterval = BLINK_INTERVAL_WIFI;

// ---- 状態変数 ----------------------------------------------------------------
volatile bool          immediateSendRequested = false;
volatile bool          keyState               = false;
volatile unsigned long lastIsrMicros          = 0;
volatile unsigned long lastKeyChangeMicros    = 0;

static unsigned long lastOnMillis          = 0;
static unsigned long lastBlinkMillis       = 0;
static unsigned long lastPingMillis        = 0;
static unsigned long lastPingSendMillis    = 0;
static unsigned long lastSyncRequestMillis = 0;
static long          delayOffsetMs         = 0;
static bool          timeSynced            = false;
static bool          ledState              = false;
static unsigned long dynamicTimeout        = 8000;
static unsigned long lastDelayRecalcMillis = 0;
static int           fixedDelayMs          = 50;
static bool          fixedDelayLocked      = false;
static bool          currentKeyState       = false;
static bool          usbMode               = false;
static int           lostPingCount         = 0;
static bool          pongReceived          = true;
static const unsigned long DEFAULT_TIMEOUT = 12000;
static int           activeProfileIndex    = -1;
static unsigned long profileSelectStart    = 0;
static const unsigned long PROFILE_SELECT_WINDOW = 10000;
static int           selectedProfileIndex  = 0;
static unsigned long fixedDelayLockUntil   = 0;
static unsigned long lastImmediateSendMillis = 0;

// ---- サンプリング ------------------------------------------------------------
static byte          keyBuf          = 0;
static int           sampleIndex     = 0;
static unsigned long sampleStartTimeMs = 0;
static unsigned long lastSampleTimeMs  = 0;
static unsigned long sampleTimes[16];

// ---- RTT / SYNC --------------------------------------------------------------
static const int RTT_HISTORY_SIZE = 5;
static long      rttHistory[RTT_HISTORY_SIZE] = {0};
static int       rttIndex = 0;
static long      pingRttMs = 0;
static const int SYNC_SAMPLE_COUNT = 10;
static int       syncSampleIndex   = 0;
static long      syncOffsets[SYNC_SAMPLE_COUNT];
static bool      syncCollecting    = false;

// ---- 関数プロトタイプ --------------------------------------------------------
bool connectToWiFi();
void requestMillisSync();
void sendKeyPacket(bool isOn, byte trxSel, uint64_t opTimeMs);
void initLed();
void clearLed();
void setLedFromProfileIndex(int index);
void setLedColor(uint8_t r, uint8_t g, uint8_t b);
void setDataColor(uint8_t r, uint8_t g, uint8_t b);
void setLedColorFromProfile(ColorProfile *color);
void flashLedProfile(ColorProfile *color, int durationMs, int repeat);
void flashOnce(ColorProfile *color, int durationMs);
void flashRedBeforeRestart();
void saveProfileIndexToEEPROM(int index);
int  loadProfileIndexFromEEPROM();
void saveWiFiProfileToEEPROM(const WiFiProfile &src, int index);
bool loadWiFiProfileFromEEPROM(WiFiProfile &dst, int index);
void clearEEPROM();
bool restoreProfilesFromEEPROM();
void getserverIP();
void saveSystemSettingsToEEPROM(const SystemSettingsEEPROM &settings);
bool loadSystemSettingsFromEEPROM(SystemSettingsEEPROM &settings);
int  rttToDelayMs(long rttMs);
void freeWiFiProfileStrings(WiFiProfile &p);
long getAverageRtt();

// ---- UDP 送受信ヘルパー ------------------------------------------------------
static void udpSend(IPAddress dest, uint16_t port, const uint8_t *data, size_t len) {
    Udp.beginPacket(dest, port);
    Udp.write(data, len);
    Udp.endPacket();
}
static int udpRecv(uint8_t *buf, size_t maxLen) {
    int sz = Udp.parsePacket();
    if (sz <= 0) return 0;
    return Udp.read(buf, min(sz, (int)maxLen));
}

// ---- ISR --------------------------------------------------------------------
void IRAM_ATTR keyISR(void *arg) {
  if (!timeSynced) return;
  unsigned long now = micros();
  if (now - lastIsrMicros < DEBOUNCE_US) return;
  lastIsrMicros = now;
  keyState = (digitalRead(KEY_PIN) == LOW);
  lastKeyChangeMicros = now;
  immediateSendRequested = true;
}

// ---- ユーティリティ ----------------------------------------------------------
int rttToDelayMs(long rttMs) {
  if (rttMs <= RTT_THRESH_1) return DELAY_VERY_LOW;
  if (rttMs <= RTT_THRESH_2) return DELAY_LOW;
  if (rttMs <= RTT_THRESH_3) return DELAY_MID;
  if (rttMs <= RTT_THRESH_4) return DELAY_HIGH;
  if (rttMs <= RTT_THRESH_5) return DELAY_VERY_HIGH;
  if (rttMs <= RTT_THRESH_6) return DELAY_VERY2_HIGH;
  if (rttMs <= RTT_THRESH_7) return DELAY_VERY3_HIGH;
  return DELAY_MAX;
}

long getAverageRtt() {
  long sum = 0;
  for (int i = 0; i < RTT_HISTORY_SIZE; i++) sum += rttHistory[i];
  return sum / RTT_HISTORY_SIZE;
}

void freeWiFiProfileStrings(WiFiProfile &p) {
  if (p.ssid)           { free(const_cast<char*>(p.ssid));           p.ssid           = nullptr; }
  if (p.password)       { free(const_cast<char*>(p.password));       p.password       = nullptr; }
  if (p.hostname)       { free(const_cast<char*>(p.hostname));       p.hostname       = nullptr; }
  if (p.serverhostname) { free(const_cast<char*>(p.serverhostname)); p.serverhostname = nullptr; }
}

// ---- アプリからのパケット ----------------------------------------------------
static void onLinkPacket(const uint8_t *p, int n) {
  // 縦振れ電鍵なので、速度(E2)・パドル左右(E3)は使わない
  if (p[0] == 0xE6 || (p[0] == 0xE5 && n >= 4 && p[1] == LINK_PID_KEY_MODE))
    wrc.sendSetting(LINK_PID_KEY_MODE, LINK_KEY_MODE);
}

/** USB / Wi-Fi を切り替えて再起動する (USB の構成は起動時にしか変えられないため) */
static void switchMode(bool toUsb) {
  EEPROM.write(EEPROM_ADDR_USB_MODE, toUsb ? 1 : 0);
  EEPROM.commit();
  for (int i = 0; i < 3; i++) { clearLed(); delay(100); setLedColorFromProfile(toUsb ? &OrangeProfile : &cyanProfile); delay(100); }
  clearLed();
  ESP.restart();
}

// ---- setup() ----------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  EEPROM.begin(EEPROM_SIZE);

  auto cfg = M5.config();
  cfg.external_spk = false;
  cfg.internal_mic = false;
  cfg.output_power = false;
  cfg.clear_display = false;
  M5.begin(cfg);

  // SD カードなし (SD_SPI_CS_PIN == -1) → スキップ
  // EEPROMからプロファイルを復元
  if (!restoreProfilesFromEEPROM()) {
    wifiProfiles[0]      = fallbackProfile;
    profileCount         = 1;
    selectedProfileIndex = 0;
  }
  if (selectedProfileIndex >= profileCount) selectedProfileIndex = 0;

  SystemSettingsEEPROM sysSettings;
  if (loadSystemSettingsFromEEPROM(sysSettings)) {
    keyRepeatCount   = constrain(sysSettings.keyRepeatCount,   1, 50);
    SAMPLE_SEND_DUP_CNT = constrain(sysSettings.sampleSendDupCnt, 1, 10);
    SAMPLE_INTERVAL_MS  = constrain(sysSettings.sampleIntervalMs,  1, 100);
    SAMPLE_SEND_AMNT    = constrain(sysSettings.sampleSendAmnt,    1, 16);
    DEBOUNCE_US         = constrain((long)sysSettings.debounceUs, 100L, 50000L);
  } else {
    sysSettings = {0xA5, 10, 1, 10, 8, 5000};
    saveSystemSettingsToEEPROM(sysSettings);
  }

  selectedProfileIndex = loadProfileIndexFromEEPROM();
  activeProfileIndex   = selectedProfileIndex;
  { uint8_t m = EEPROM.read(EEPROM_ADDR_USB_MODE); usbMode = (m == 0xFF) ? fallbackUsbMode : (m == 1); }

  if (profileCount == 0 && !usbMode) return;
  if (selectedProfileIndex >= profileCount) selectedProfileIndex = 0;
  activeProfileIndex = selectedProfileIndex;

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(KEY_PIN,    INPUT_PULLUP);
  pinMode(MBTN_PIN,   INPUT_PULLUP);
  profileSelectStart = millis();

  initLed();
  if (usbMode) { setLedColorFromProfile(&OrangeProfile); beginMidi(); }   // 待たずに USB を始める
  else         setLedFromProfileIndex(selectedProfileIndex);

  // 10 秒間: 長押し 1 秒=USB/Wi-Fi 切替 (再起動する)、短押し=Wi-Fi プロファイル切替
  // USB モードでアプリとつながったら、すぐ抜ける
  while (millis() - profileSelectStart < PROFILE_SELECT_WINDOW) {
    if (usbMode && pollMidi()) break;
    if (digitalRead(BUTTON_PIN) == LOW) {
      unsigned long pressStart = millis();
      delay(20);
      while (digitalRead(BUTTON_PIN) == LOW && millis() - pressStart < 3000) delay(10);
      unsigned long dur = millis() - pressStart;
      if (dur >= 1000) {
        switchMode(!usbMode);
      } else if (!usbMode && profileCount > 0) {
        selectedProfileIndex = (selectedProfileIndex + 1) % profileCount;
        setLedFromProfileIndex(selectedProfileIndex);
      }
    }
    delay(usbMode ? 2 : 20);
  }

  EEPROM.write(EEPROM_ADDR_USB_MODE, usbMode ? 1 : 0);
  EEPROM.commit();
  saveProfileIndexToEEPROM(selectedProfileIndex);
  EEPROM.end();
  activeProfileIndex = selectedProfileIndex;

  gpio_set_direction((gpio_num_t)BUTTON_PIN, GPIO_MODE_DISABLE);
  if (usbMode) return;   // キーは loop() で読む

  gpio_install_isr_service(ESP_INTR_FLAG_DEFAULT);
  gpio_set_intr_type((gpio_num_t)KEY_PIN, GPIO_INTR_ANYEDGE);
  gpio_isr_handler_add((gpio_num_t)KEY_PIN, keyISR, NULL);

  // ---- WiFi モード ---------------------------------------------------------
  connectToWiFi();
  getserverIP();
  Udp.begin(LOCAL_PORT);
  syncCollecting  = true;
  syncSampleIndex = 0;
  requestMillisSync();
  lastPingMillis = millis();
}

// ---- USB モードの loop() -----------------------------------------------------
static void loopUsb() {
  static bool    sw = false, on = false, wasAlive = false;
  static int64_t lastEdge = 0, onAt = 0;
  static int     led = -1;                    // 表示中の状態 (変わった時だけ書き換える)
  bool a = pollMidi();
  int64_t now = nowMs64();

  // 接点: 最初の変化ですぐ反応し、その後 DEBOUNCE_US は次の変化を受け付けない
  bool down = (digitalRead(KEY_PIN) == LOW) || (digitalRead(MBTN_PIN) == LOW);
  if (down != sw && now - lastEdge >= (int64_t)((DEBOUNCE_US + 999) / 1000)) {
    sw = down; lastEdge = now;
    if (down && a)      { on = true;  onAt = now; wrc.sendKey(true, now, now); }
    else if (!down && on) { on = false; wrc.sendKey(false, now, now); }
  }
  // 押しっぱなしの上限
  if (on && now - onAt > (int64_t)MAX_ON_DURATION) { on = false; wrc.sendKey(false, now, now); }
  if (!a && wasAlive) on = false;
  wasAlive = a;

  int want = !a ? ((now / 500) % 2 ? 0 : 1) : on ? 3 : 2;
  if (want != led) {
    led = want;
    if (want == 0)      clearLed();
    else if (want == 1) setLedColorFromProfile(&OrangeProfile);
    else                setLedColor(0, 0, want == 3 ? 255 : 20);
  }
  delay(1);
}

// ---- loop() -----------------------------------------------------------------
void loop() {
  if (usbMode) { loopUsb(); return; }
  unsigned long nowMicros = micros();
  unsigned long nowMillis = millis();
  byte trxCode = 0x01;

  // ---- 以下: Wi-Fi モード ----------------------------------------------------

  // SYNC 収集中かつ接続あり
  static bool syncRequested = false;
  static unsigned long lastSyncRetryMillis = 0;

  bool isConnected;
  isConnected = (WiFi.status() == WL_CONNECTED);

  if (!timeSynced && isConnected) {
    if (!syncRequested || millis() - lastSyncRetryMillis >= 2000) {
      requestMillisSync();
      syncRequested   = true;
      syncCollecting  = true;
      syncSampleIndex = 0;
      lastSyncRetryMillis = millis();
    }
  }

  // メカニカルボタン補助 (MBTN_PIN)
  {
    static bool lastMbtnState = HIGH;
    bool mbtnState = digitalRead(MBTN_PIN);
    if (mbtnState != lastMbtnState) {
      lastMbtnState = mbtnState;
      keyState = (mbtnState == LOW);
      if (mbtnState == LOW) setDataColor(255, 0, 0);
      else                  setDataColor(0, 255, 0);
      immediateSendRequested = true;
      lastKeyChangeMicros = micros();
    }
  }

  // 即時送信
  bool doSend = false, sendState = false;
  unsigned long isrMicros = 0;
  noInterrupts();
  if (immediateSendRequested) {
    doSend    = true;
    sendState = keyState;
    isrMicros = lastKeyChangeMicros;
    immediateSendRequested = false;
  }
  interrupts();

  if (doSend && timeSynced) {
    fixedDelayLocked = true;
    currentKeyState  = sendState;
    uint64_t opTimeMs = (isrMicros/1000) + delayOffsetMs + fixedDelayMs;
    int repeat = currentKeyState ? 1 : 3;
    for (int i = 0; i < repeat; i++) {
      sendKeyPacket(currentKeyState, trxCode, opTimeMs);
      taskYIELD();
    }
    lastOnMillis = currentKeyState ? nowMillis : lastOnMillis;
    lastImmediateSendMillis = millis();
  }

  // サンプリング送信
  if (timeSynced && millis() - lastSampleTimeMs >= SAMPLE_INTERVAL_MS) {
    if (immediateSendRequested) return;
    lastSampleTimeMs = millis();
    bool down = (digitalRead(KEY_PIN) == LOW);
    if (sampleIndex == 0) { sampleStartTimeMs = millis(); keyBuf = 0; }
    sampleTimes[sampleIndex] = millis();
    if (down) keyBuf |= (1 << sampleIndex);
    sampleIndex++;
    if (sampleIndex >= SAMPLE_SEND_AMNT) {
      byte pkt[21];
      pkt[0] = trxCode; pkt[1] = keyBuf;
      pkt[2] = (sampleStartTimeMs>>16)&0xFF;
      pkt[3] = (sampleStartTimeMs>>8)&0xFF;
      pkt[4] =  sampleStartTimeMs&0xFF;
      for (int i = 0; i < SAMPLE_SEND_AMNT; i++)
        pkt[5+i] = (byte)constrain(sampleTimes[i]-sampleStartTimeMs, 0, 255);
      for (int i = 0; i < SAMPLE_SEND_DUP_CNT; i++) {
        udpSend(serverIP, SERVER_PORT, pkt, 5+SAMPLE_SEND_AMNT);
        taskYIELD();
      }
      sampleIndex = 0;
    }
  }

  // UDP 受信
  if (isConnected) {
    byte buf[12];
    int size = udpRecv(buf, sizeof(buf));
    if (size > 0) {
      // 診断: シアンフラッシュ = UDP受信
      setLedColor(0, 255, 255); delay(150); clearLed();

      if (size == 9 && buf[0] == 0xE1) {
        uint64_t serverRecvMs = 0;
        for (int i = 0; i < 8; i++) serverRecvMs = (serverRecvMs<<8)|buf[1+i];
        long offset = (long)serverRecvMs - (long)nowMillis;

        if (!usbMode && offset < 3000) { flashRedBeforeRestart(); ESP.restart(); return; }

        if (syncCollecting) {
          if (syncSampleIndex < SYNC_SAMPLE_COUNT) syncOffsets[syncSampleIndex++] = offset;
          if (syncSampleIndex >= SYNC_SAMPLE_COUNT) {
            long minOff = syncOffsets[0];
            for (int i = 1; i < SYNC_SAMPLE_COUNT; i++)
              if (syncOffsets[i] < minOff) minOff = syncOffsets[i];
            delayOffsetMs  = minOff;
            timeSynced     = true;
            syncCollecting = false;
            fixedDelayLocked   = true;
            fixedDelayLockUntil = millis() + 30000;
            blinkInterval  = BLINK_INTERVAL_SYNC;
            rttIndex = 0;
            for (int i = 0; i < RTT_HISTORY_SIZE; i++) rttHistory[i] = 0;
            sampleIndex = 0; keyBuf = 0;
            lastSampleTimeMs    = millis();
            lastSyncRequestMillis = millis();
            lastSyncRetryMillis   = millis();
            setLedColorFromProfile(&RedProfile); delay(100);
            currentKeyState ? setLedColorFromProfile(&GreenProfile) : setLedColor(0, 0, 20);  // idle = 薄青
          } else {
            requestMillisSync();
            lastSyncRetryMillis = millis();
          }
          return;
        }

        delayOffsetMs    = offset;
        timeSynced       = true;
        fixedDelayMs     = usbMode ? 100 : rttToDelayMs(pingRttMs);
        fixedDelayLocked = true;
        fixedDelayLockUntil = millis() + 30000;
        lastPingMillis   = nowMillis;
        lastPingSendMillis = nowMillis;
        blinkInterval    = BLINK_INTERVAL_SYNC;
        rttIndex = 0;
        for (int i = 0; i < RTT_HISTORY_SIZE; i++) rttHistory[i] = 0;
        sampleIndex = 0; keyBuf = 0;
        lastSampleTimeMs     = nowMillis;
        lastSyncRequestMillis = nowMillis;
        lastSyncRetryMillis   = nowMillis;
        setLedColorFromProfile(&RedProfile); delay(100);
        currentKeyState ? setLedColorFromProfile(&GreenProfile) : setLedColor(0, 0, 20);  // idle = 薄青
      }
      else if (size == 1 && buf[0] == 0xFE) {
        pongReceived = true;
        long rtt = nowMillis - lastPingSendMillis;
        rttHistory[rttIndex] = rtt;
        rttIndex = (rttIndex+1) % RTT_HISTORY_SIZE;
        pingRttMs = getAverageRtt();
        if (!fixedDelayLocked && !currentKeyState && (millis()-lastOnMillis > 1000)) {
          fixedDelayMs     = rttToDelayMs(pingRttMs);
          fixedDelayLocked = true;
        }
        lastPingMillis = nowMillis;
      }
    }
  }

  // PING 送信
  if (timeSynced && nowMillis - lastPingSendMillis > PING_INTERVAL) {
    if (!pongReceived && !currentKeyState) lostPingCount++;
    else if (currentKeyState)             lostPingCount = 0;
    pongReceived = false;
    byte ping = 0xFF;
    udpSend(serverIP, SERVER_PORT, &ping, 1);
    lastPingSendMillis = nowMillis;
  }

  // RTT 再計算
  if (timeSynced && nowMillis - lastDelayRecalcMillis >= ReCal_RTT) {
    lastDelayRecalcMillis = nowMillis;
    pingRttMs = getAverageRtt();
    if (!fixedDelayLocked) fixedDelayMs = rttToDelayMs(pingRttMs);
  }

  // タイムアウト検出
  if (timeSynced && nowMillis - lastPingMillis >= dynamicTimeout) {
    timeSynced       = false;
    blinkInterval    = BLINK_INTERVAL_WIFI;
    fixedDelayLocked = false;
  }

  if (timeSynced && !currentKeyState && (millis()-lastOnMillis >= 5000))
    fixedDelayLocked = false;

  // LED 表示
  //   timeSynced 中     : 薄青で常時点灯 (Server の青と統一感を持たせる)
  //                       キー Down 時は明青に切替 (sendKeyPacket() で別途設定)
  //   !timeSynced 時    : 緑で点滅 (従来通り。接続模索中の視認用)
  if (timeSynced) {
    if (!currentKeyState) setLedColor(0, 0, 20);  // 薄青 (idle)
    // currentKeyState の時は sendKeyPacket() で赤/明青を表示するためここでは触らない
  } else if (nowMillis - lastBlinkMillis >= blinkInterval) {
    ledState = !ledState;
    ledState ? setLedColorFromProfile(&GreenProfile) : clearLed();
    lastBlinkMillis = nowMillis;
  }

  // WiFi 切断検出 (WiFi モードのみ)
  if (!usbMode && WiFi.status() != WL_CONNECTED) {
    timeSynced       = false;
    blinkInterval    = BLINK_INTERVAL_WIFI;
    fixedDelayLocked = false;
    static unsigned long lastReconnectMs = 0;
    if (nowMillis - lastReconnectMs >= 30000) {
      lastReconnectMs = nowMillis;
      WiFiProfile &rp = wifiProfiles[activeProfileIndex];
      WiFi.begin(rp.ssid, rp.password);
    }
  }

  // SYNC 再送
  if (!timeSynced && isConnected && millis()-lastSyncRetryMillis >= 5000) {
    syncCollecting  = true;
    syncSampleIndex = 0;
    requestMillisSync();
    lastSyncRetryMillis = millis();
  }
  if (!timeSynced) return;

  // ON 安全対策
  if (currentKeyState && nowMillis - lastOnMillis > MAX_ON_DURATION) {
    currentKeyState = false;
    uint64_t opTimeMs = nowMillis + delayOffsetMs + fixedDelayMs;
    sendKeyPacket(false, trxCode, opTimeMs);
  }

  if (fixedDelayLocked && millis() > fixedDelayLockUntil) fixedDelayLocked = false;

  delay(1);
}

// =============================================================================
// WiFi 接続
// =============================================================================
bool connectToWiFi() {
  WiFiProfile &profile = wifiProfiles[activeProfileIndex];
  if (!profile.isApMode && profile.hostname && strlen(profile.hostname) > 0)
    WiFi.setHostname(profile.hostname);
  if (profile.hasIP)
    WiFi.config(profile.localIP, profile.gateway, profile.subnet);
  esp_wifi_set_ps(WIFI_PS_NONE);
  WiFi.begin(profile.ssid, profile.password);
  if (profile.isApMode) esp_wifi_set_max_tx_power(84);
  for (int t = 0; t < 60; t++) {
    if (WiFi.status() == WL_CONNECTED) {
      serverIP = profile.serverIP;
      dynamicTimeout = DEFAULT_TIMEOUT;
      return true;
    }
    delay(500);
  }
  return false;
}

// =============================================================================
// SYNC 要求
// =============================================================================
void requestMillisSync() {
  lastSyncRequestMillis = millis();
  lastPingSendMillis    = lastSyncRequestMillis;
  byte pkt[5] = {
    0xE0,
    (byte)((lastSyncRequestMillis>>24)&0xFF),
    (byte)((lastSyncRequestMillis>>16)&0xFF),
    (byte)((lastSyncRequestMillis>>8)&0xFF),
    (byte)( lastSyncRequestMillis&0xFF)
  };
  udpSend(serverIP, SERVER_PORT, pkt, 5);
  // 診断: 黄色フラッシュ = sync送信試行
  setLedColor(255, 200, 0); delay(80); clearLed();
}

// =============================================================================
// キーパケット送信
// =============================================================================
void sendKeyPacket(bool isOn, byte trxSel, uint64_t opTimeMs) {
  byte pkt[10];
  pkt[0] = isOn ? 0x01 : 0x00;
  pkt[1] = trxSel;
  for (int i = 0; i < 8; i++) pkt[2+i] = (opTimeMs>>(56-i*8))&0xFF;
  for (int i = 0; i < keyRepeatCount; i++) {
    udpSend(serverIP, SERVER_PORT, pkt, 10);
    taskYIELD();
  }
  // Key Down = 赤 (送信中) / Key Up = 薄青 (sync 維持時の idle 表示)
  isOn ? setLedColorFromProfile(&RedProfile) : (timeSynced ? setLedColor(0, 0, 20) : clearLed());
}

void flashRedBeforeRestart() {
  for (int i = 0; i < 3; i++) {
    setLedColorFromProfile(&RedProfile); delay(100);
    clearLed(); delay(100);
  }
}

// =============================================================================
// mDNS サーバー IP 解決
// =============================================================================
void getserverIP() {
  WiFiProfile &profile = wifiProfiles[activeProfileIndex];
  if (!profile.hasIP && profile.serverhostname && strlen(profile.serverhostname) > 0) {
    if (!MDNS.begin(profile.hostname)) return;
    String hostname = profile.serverhostname;
    delay(1000);
    if (!hostname.endsWith(".local")) hostname += ".local";
    String queryName = hostname; queryName.replace(".local", "");
    IPAddress resolved;
    for (int i = 0; i < HOSTNAME_RESTIME; i++) {
      resolved = MDNS.queryHost(queryName);
      if (resolved != INADDR_NONE) break;
      delay(1000);
    }
    if (resolved != INADDR_NONE) serverIP = resolved;
  } else {
    serverIP = profile.serverIP;
  }
}

// =============================================================================
// LED
// =============================================================================
void setLedColor(uint8_t r, uint8_t g, uint8_t b) {
  pixels.setPixelColor(0, pixels.Color(r,g,b)); pixels.show();
}
void setDataColor(uint8_t r, uint8_t g, uint8_t b) {
  pixelData.setPixelColor(0, pixelData.Color(r,g,b)); pixelData.show();
}
void setLedColorFromProfile(ColorProfile *color) {
  if (!color) return; setLedColor(color->r, color->g, color->b);
}
void flashLedProfile(ColorProfile *color, int durationMs, int repeat) {
  if (!color) return;
  for (int i = 0; i < repeat; i++) {
    setLedColorFromProfile(color); delay(durationMs);
    setLedColor(0,0,0);            delay(durationMs);
  }
}
void flashOnce(ColorProfile *color, int durationMs) {
  if (!color) return;
  setLedColorFromProfile(color); delay(durationMs); setLedColor(0,0,0);
}
void initLed() {
  pixels.begin(); pixels.setBrightness(50);
  pixelData.begin(); pixelData.setBrightness(50);
}
void setLedFromProfileIndex(int index) {
  if (index >= 0 && index < profileCount)
    setLedColorFromProfile(wifiProfiles[index].color);
}
void clearLed() {
  pixels.clear(); pixels.show();
  pixelData.clear(); pixelData.show();
}

// =============================================================================
// EEPROM
// =============================================================================
void saveProfileIndexToEEPROM(int index) {
  EEPROM.write(EEPROM_ADDR_PROFILE_INDEX, index); EEPROM.commit();
}
int loadProfileIndexFromEEPROM() {
  byte val = EEPROM.read(EEPROM_ADDR_PROFILE_INDEX);
  return (val < MAX_WIFI_PROFILES) ? val : 0;
}

void saveWiFiProfileToEEPROM(const WiFiProfile &src, int index) {
  if (!src.ssid || strlen(src.ssid)==0) return;
  WiFiProfileEEPROM dst; memset(&dst, 0, sizeof(dst));
  dst.magic = PROFILE_MAGIC;
  strncpy(dst.ssid,     src.ssid,     MAX_SSID_LEN);
  strncpy(dst.password, src.password, MAX_PASS_LEN);
  if (src.hostname)       strncpy(dst.hostname,       src.hostname,       MAX_HOSTNAME_LEN);
  if (src.serverhostname) strncpy(dst.serverhostname, src.serverhostname, MAX_HOSTNAME_LEN);
  for (int i=0;i<4;i++) {
    dst.localIP[i]=src.localIP[i]; dst.gateway[i]=src.gateway[i];
    dst.subnet[i]=src.subnet[i];   dst.serverIP[i]=src.serverIP[i];
  }
  dst.isApMode = src.isApMode; dst.hasIP = src.hasIP;
  if      (src.color==&cyanProfile)    dst.colorId=0;
  else if (src.color==&MagentaProfile) dst.colorId=1;
  else if (src.color==&yellowProfile)  dst.colorId=2;
  else if (src.color==&RedProfile)     dst.colorId=3;
  else if (src.color==&BlueProfile)    dst.colorId=4;
  else if (src.color==&GreenProfile)   dst.colorId=5;
  else if (src.color==&WhiteProfile)   dst.colorId=6;
  else                                 dst.colorId=0;
  EEPROM.put(EEPROM_ADDR_PROFILE_BASE + index*sizeof(WiFiProfileEEPROM), dst);
  EEPROM.commit();
}

bool loadWiFiProfileFromEEPROM(WiFiProfile &dst, int index) {
  WiFiProfileEEPROM raw;
  EEPROM.get(EEPROM_ADDR_PROFILE_BASE + index*sizeof(WiFiProfileEEPROM), raw);
  if (raw.magic != PROFILE_MAGIC) return false;
  freeWiFiProfileStrings(dst);
  dst.ssid     = strdup(raw.ssid);
  dst.password = strdup(raw.password);
  dst.localIP  = IPAddress(raw.localIP);
  dst.gateway  = IPAddress(raw.gateway);
  dst.subnet   = IPAddress(raw.subnet);
  dst.serverIP = IPAddress(raw.serverIP);
  dst.isApMode = raw.isApMode; dst.hasIP = raw.hasIP;
  dst.hostname       = strdup(raw.hostname);
  dst.serverhostname = strdup(raw.serverhostname);
  const ColorProfile *tbl[] = {&cyanProfile,&MagentaProfile,&yellowProfile,
                                &RedProfile, &BlueProfile,   &GreenProfile, &WhiteProfile};
  dst.color = (raw.colorId < 7) ? const_cast<ColorProfile*>(tbl[raw.colorId]) : &RedProfile;
  return true;
}

void clearEEPROM() {
  for (int i=0;i<EEPROM_SIZE;i++) EEPROM.write(i,0xFF);
  EEPROM.commit(); delay(100);
}

bool restoreProfilesFromEEPROM() {
  profileCount = 0;
  for (int i=0;i<MAX_WIFI_PROFILES;i++)
    if (loadWiFiProfileFromEEPROM(wifiProfiles[i],i)) profileCount++;
  return profileCount > 0;
}

void saveSystemSettingsToEEPROM(const SystemSettingsEEPROM &s) {
  EEPROM.put(EEPROM_ADDR_SETTINGS, s); EEPROM.commit();
}
bool loadSystemSettingsFromEEPROM(SystemSettingsEEPROM &s) {
  EEPROM.get(EEPROM_ADDR_SETTINGS, s);
  return s.magic == 0xA5;
}
