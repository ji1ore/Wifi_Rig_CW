#pragma once
/*
 * Wifi_Rig_CW Ver1.44  USB MIDI でスマホアプリとやりとりする部分 (ATOM S3 Lite 版 / DualKey 版で共通)
 *
 * 1 パケットを SysEx 1 つに入れる:  F0 7D 46 4C <上位4bit 下位4bit>... F7   (F2A Keyer Link と同じ形)
 *   機器 → アプリ : E0 時刻要求 / 01|00 01 +時刻8バイト キー / E2 速度 / E5 設定の通知
 *   アプリ → 機器 : E1 +スマホの時刻8バイト(ms) / E2 速度 / E3 パドル左右 / E5 設定 / E6 設定の通知を始める
 *
 * このファイルは Arduino に依存しない (PC で試験できるように)。
 */
#include <stdint.h>
#include <string.h>

class WrcLink {
public:
  /** USB MIDI の 4 バイトを 1 つ送る。送れなければ false */
  bool (*txEvent)(const uint8_t ev[4]) = nullptr;
  /** 送信バッファが空くのを約 1ms 待つ */
  void (*waitTx)() = nullptr;
  /** E1 以外の、アプリからのパケット */
  void (*onPacket)(const uint8_t *p, int n) = nullptr;

  static const int      ALIVE_MS   = 5000;   // これだけ E1 が来なければ、アプリはいないとみなす
  static const int      SYNC_MS    = 1500;
  static const int      SYNC_FAST  = 200;    // つながった直後は細かく測る
  static const int      N_SAMPLES  = 8;

  /** アプリが応答していて、時刻も合っている */
  bool alive(int64_t now) const { return nSamples > 0 && now - lastRespMs < ALIVE_MS; }

  /** スマホの時刻 − 本体の時刻 (ms)。往復の一番短い測定を使う */
  int64_t offset() const {
    int b = 0;
    for (int i = 1; i < nSamples; i++) if (rtt[i] < rtt[b]) b = i;
    return nSamples ? off[b] : 0;
  }

  /** loop() から毎回呼ぶ */
  void tick(int64_t now) {
    if (nSamples > 0 && now - lastRespMs >= ALIVE_MS) reset();
    int64_t iv = (nSamples > 0 && nSamples < N_SAMPLES) ? SYNC_FAST : SYNC_MS;
    if (now - lastTryMs >= iv) {
      lastTryMs = now;
      uint32_t t = (uint32_t)now;
      uint8_t p[5] = {0xE0, (uint8_t)(t >> 24), (uint8_t)(t >> 16), (uint8_t)(t >> 8), (uint8_t)t};
      if (send(p, 5, 0)) { sentMs = now; waiting = true; }
    }
  }

  /** USB が抜けた・アプリがいなくなった */
  void reset() { nSamples = 0; pos = 0; waiting = false; inSx = false; }

  /** キーの ON/OFF を、起きた時刻 (本体の ms) つきで送る。
   *  アプリがいない間は送らない (USB のバッファに残り、アプリを開いた時にまとめて出てしまうため) */
  bool sendKey(bool on, int64_t atMs, int64_t now) {
    if (!alive(now)) return false;
    uint64_t t = (uint64_t)(atMs + offset());
    uint8_t p[10] = {(uint8_t)(on ? 1 : 0), 1};
    for (int i = 0; i < 8; i++) p[2 + i] = (uint8_t)(t >> (56 - 8 * i));
    return send(p, 10, 20);
  }

  bool sendWpm(int w)               { uint8_t p[2] = {0xE2, (uint8_t)w}; return send(p, 2, 5); }
  bool sendSetting(int id, int v)   { uint8_t p[4] = {0xE5, (uint8_t)id, (uint8_t)(v >> 8), (uint8_t)v}; return send(p, 4, 5); }

  /** 受け取った USB MIDI の 4 バイト */
  void rxEvent(const uint8_t ev[4], int64_t now) {
    static const uint8_t LEN[16] = {0, 0, 2, 3, 3, 1, 2, 3, 3, 3, 3, 3, 2, 2, 3, 1};
    int n = LEN[ev[0] & 0x0F];
    for (int i = 0; i < n; i++) rxByte(ev[1 + i], now);
  }

private:
  int64_t rtt[N_SAMPLES], off[N_SAMPLES];
  int     nSamples = 0, pos = 0;
  int64_t lastRespMs = 0, lastTryMs = -100000, sentMs = 0;
  bool    waiting = false, inSx = false;
  uint8_t sx[64];
  int     sxLen = 0;

  bool send(const uint8_t *p, int n, int waitMs) {
    uint8_t b[5 + 2 * 16];
    if (n > 16 || !txEvent) return false;
    int k = 0;
    b[k++] = 0xF0; b[k++] = 0x7D; b[k++] = 0x46; b[k++] = 0x4C;
    for (int i = 0; i < n; i++) { b[k++] = p[i] >> 4; b[k++] = p[i] & 0x0F; }
    b[k++] = 0xF7;
    for (int i = 0; i < k; i += 3) {
      int left = k - i;
      uint8_t ev[4] = {(uint8_t)(left > 3 ? 0x04 : 0x04 + left), b[i], (uint8_t)(left > 1 ? b[i + 1] : 0), (uint8_t)(left > 2 ? b[i + 2] : 0)};
      while (!txEvent(ev)) {
        if (waitMs-- <= 0) return false;     // 途中で切れても、アプリは次の F0 で読み直す
        if (waitTx) waitTx();
      }
    }
    return true;
  }

  void rxByte(uint8_t b, int64_t now) {
    if (b >= 0xF8) return;                    // リアルタイムは無視
    if (b == 0xF0) { inSx = true; sxLen = 0; return; }
    if (b == 0xF7) { if (inSx) sxDone(now); inSx = false; return; }
    if (b & 0x80)  { inSx = false; return; }
    if (!inSx) return;
    if (sxLen >= (int)sizeof(sx)) { inSx = false; return; }
    sx[sxLen++] = b;
  }

  void sxDone(int64_t now) {
    if (sxLen < 5 || sx[0] != 0x7D || sx[1] != 0x46 || sx[2] != 0x4C || (sxLen - 3) % 2) return;
    uint8_t p[32];
    int n = (sxLen - 3) / 2;
    for (int i = 0; i < n; i++) p[i] = (uint8_t)((sx[3 + 2 * i] << 4) | (sx[4 + 2 * i] & 0x0F));
    if (p[0] == 0xE1) { if (n >= 9) gotTime(p, now); return; }
    if (onPacket) onPacket(p, n);
  }

  void gotTime(const uint8_t *p, int64_t now) {
    if (!waiting) return;                     // 頼んでいない応答 (古いもの) は使わない
    waiting = false;
    uint64_t t = 0;
    for (int i = 0; i < 8; i++) t = (t << 8) | p[1 + i];
    int64_t o = (int64_t)t - (sentMs + now) / 2;
    if (nSamples > 0) {
      int64_t d = o - offset();
      if (d > 1000 || d < -1000) { nSamples = 0; pos = 0; }   // スマホの時計が変わった
    }
    rtt[pos] = now - sentMs; off[pos] = o;
    pos = (pos + 1) % N_SAMPLES;
    if (nSamples < N_SAMPLES) nSamples++;
    lastRespMs = now;
  }
};
