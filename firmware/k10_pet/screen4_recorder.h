// 화면 4 · 녹음기 (만드는 순서 5번, 메모리 카드가 있을 때만)
// A = 녹음 시작, 다시 A = 멈춤. 녹음하는 동안 B로 다른 화면에 가도 녹음은 이어진다 (빨간 불이 켜져 있다).
//
// K10 공식 녹음 기능은 "몇 초 녹음해서 카드에 저장"(recordSaveToTFCard) 하나뿐이고, 도중에 멈추는 명령이 없다.
// 그래서 REC_CHUNK_SEC 초짜리 조각을 이어서 녹음하고, 멈추면 조각들을 한 파일(rec_001.wav)로 붙인다.
// 멈춘 뒤에 녹음된 꼬리는 잘라 낸다. 조각과 조각 사이는 아주 짧게 끊길 수 있다 (실물 확인 전).
//   REC_BACKGROUND 1: 녹음을 뒤에서 돌린다 → 녹음 중에 다른 화면으로 갈 수 있다
//   REC_BACKGROUND 0: 한 조각이 끝날 때마다 A를 눌렀는지 본다 → 녹음 중에는 화면을 못 옮긴다 (1 에서 판이 꺼질 때 쓴다)
#pragma once

enum RecState { REC_IDLE = 0, REC_ON, REC_STOPPING, REC_SAVING };
static volatile int gRec = REC_IDLE;
static volatile bool gRecStopAsk = false;          // 멈춰 달라고 했나
static volatile unsigned long gRecStartMs = 0;     // 녹음을 시작한 때
static volatile unsigned long gRecStopMs = 0;      // 멈추기를 누른 때
static volatile unsigned long gRecChunkStartMs = 0;// 지금 조각을 시작한 때
static volatile int gRecSavePct = 0;               // 붙이는 중 몇 %
static volatile bool gRecDone = false;             // 방금 한 건이 끝났다 (본 프로그램이 한 번 읽고 지운다)
static volatile bool gRecFailed = false;
static volatile unsigned long gRecLastSec = 0;     // 마지막 녹음 길이(초)
static int gRecCount = -1;                         // 카드에 있는 녹음 파일 수
static int gRecNum = 0;                            // 지금 녹음의 번호
static String gRecLast = "";
static int gRecShownSec = -1, gRecShownState = -1, gRecShownPct = -1;

static bool recBusy() { return gRec != REC_IDLE; }

static const int REC_MAX_CHUNKS = (REC_MAX_SEC + REC_CHUNK_SEC - 1) / REC_CHUNK_SEC > 99 ? 99 : (REC_MAX_SEC + REC_CHUNK_SEC - 1) / REC_CHUNK_SEC;

// 카드에서 rec_001.wav, rec_002.wav ... 중 비어 있는 다음 번호를 찾는다
static int recNextNumber() {
  int n = 1;
  char path[24];
  while (n < 1000) {
    snprintf(path, sizeof(path), "/rec_%03d.wav", n);
    if (!SD.exists(path)) break;
    n++;
  }
  return n;
}

// ---------------------------------------------------------------------
// 소리 파일(WAV) 붙이기
// ---------------------------------------------------------------------
struct WavInfo {
  bool ok = false;
  uint32_t dataOff = 0;     // 소리 자료가 시작하는 자리
  uint32_t dataLen = 0;     // 소리 자료 길이 (바이트)
  uint32_t byteRate = 0;    // 1초에 몇 바이트
  uint16_t blockAlign = 0;  // 소리 한 칸의 바이트 수 (이 배수로만 자른다)
};

static uint32_t recLe32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static void recPut32(uint8_t *p, uint32_t v) { p[0] = v & 0xFF; p[1] = (v >> 8) & 0xFF; p[2] = (v >> 16) & 0xFF; p[3] = (v >> 24) & 0xFF; }

// 파일 머리를 읽어 소리 자료가 어디서 시작하고 얼마나 긴지 알아낸다.
// 머리에 적힌 길이가 0이거나 파일보다 크면 (녹음기가 길이를 안 고쳐 쓴 경우) 파일 끝까지로 본다.
static WavInfo wavParse(File &f) {
  WavInfo w;
  uint8_t h[16];
  uint32_t size = f.size();
  f.seek(0);
  if (f.read(h, 12) != 12 || memcmp(h, "RIFF", 4) != 0 || memcmp(h + 8, "WAVE", 4) != 0) return w;
  uint32_t pos = 12;
  while (pos + 8 <= size) {
    f.seek(pos);
    if (f.read(h, 8) != 8) break;
    uint32_t len = recLe32(h + 4);
    bool isFmt = memcmp(h, "fmt ", 4) == 0, isData = memcmp(h, "data", 4) == 0;
    if (isFmt && len >= 16 && f.read(h, 16) == 16) {
      w.byteRate = recLe32(h + 8);
      w.blockAlign = (uint16_t)(h[12] | (h[13] << 8));
    }
    if (isData) {
      w.dataOff = pos + 8;
      uint32_t rest = size - w.dataOff;
      w.dataLen = (len == 0 || len > rest) ? rest : len;
      w.ok = true;
      break;
    }
    pos += 8 + len + (len & 1);
  }
  return w;
}

static uint8_t gRecBuf[4096];

static void recChunkPath(int n, char *k10path, char *sdpath) {
  if (k10path) snprintf(k10path, 20, "S:/rt%02d.wav", n);
  if (sdpath) snprintf(sdpath, 20, "/rt%02d.wav", n);
}

static void recRemoveChunks(int upTo) {
  char p[20];
  for (int i = 1; i <= upTo; i++) {
    recChunkPath(i, nullptr, p);
    if (SD.exists(p)) SD.remove(p);
  }
}

// 조각 1..n 을 outPath 한 파일로 붙인다. 마지막 조각은 lastKeepMs 만큼만 쓴다 (0 = 전부).
// 붙인 소리의 길이(초)를 seconds 에 돌려준다.
static bool recMerge(int n, unsigned long lastKeepMs, const char *outPath, unsigned long &seconds) {
  seconds = 0;
  if (n < 1) return false;
  char p[20];
  recChunkPath(1, nullptr, p);
  File first = SD.open(p, FILE_READ);
  if (!first) return false;
  WavInfo head = wavParse(first);
  if (!head.ok || head.dataOff > sizeof(gRecBuf)) {
    // 머리를 못 읽었다: 붙이지 못하니 첫 조각만 이름을 바꿔 남긴다
    first.close();
    if (SD.exists(outPath)) SD.remove(outPath);
    return SD.rename(p, outPath);
  }
  if (SD.exists(outPath)) SD.remove(outPath);
  File out = SD.open(outPath, FILE_WRITE);
  if (!out) { first.close(); return false; }

  // 1) 첫 조각의 머리를 그대로 쓴다 (길이는 맨 끝에 고쳐 적는다)
  first.seek(0);
  first.read(gRecBuf, head.dataOff);
  out.write(gRecBuf, head.dataOff);
  first.close();

  // 2) 조각마다 소리 자료만 이어 붙인다
  uint32_t total = 0;
  bool ok = true;
  for (int i = 1; i <= n && ok; i++) {
    recChunkPath(i, nullptr, p);
    File in = SD.open(p, FILE_READ);
    if (!in) continue;                      // 빠진 조각은 건너뛴다
    WavInfo w = wavParse(in);
    if (w.ok) {
      uint32_t want = w.dataLen;
      uint32_t rate = w.byteRate ? w.byteRate : head.byteRate;
      if (i == n && lastKeepMs > 0 && rate > 0) {
        uint32_t keep = (uint32_t)((uint64_t)rate * lastKeepMs / 1000ULL);
        if (keep < want) want = keep;
      }
      uint16_t align = w.blockAlign ? w.blockAlign : head.blockAlign;
      if (align > 1) want -= want % align;
      in.seek(w.dataOff);
      uint32_t left = want;
      while (left > 0) {
        size_t ask = left > sizeof(gRecBuf) ? sizeof(gRecBuf) : left;
        int got = in.read(gRecBuf, ask);
        if (got <= 0) break;
        if (out.write(gRecBuf, got) != (size_t)got) { ok = false; break; }   // 카드가 꽉 참
        left -= got;
        total += got;
      }
    }
    in.close();
    gRecSavePct = i * 100 / n;
  }

  // 3) 머리의 길이 두 곳을 고쳐 적는다
  uint8_t four[4];
  recPut32(four, head.dataOff - 8 + total);
  out.seek(4);
  out.write(four, 4);
  recPut32(four, total);
  out.seek(head.dataOff - 4);
  out.write(four, 4);
  out.close();
  if (head.byteRate) seconds = total / head.byteRate;
  return ok && total > 0;
}

// ---------------------------------------------------------------------
// 녹음 한 건: 조각을 이어 녹음 → 멈추면 붙이기
// ---------------------------------------------------------------------
static bool recStopWanted();   // 본 프로그램(k10_pet.ino)에 있다: REC_BACKGROUND 0 일 때 A를 눌렀나
static void recorderDraw();

static void recWork() {
  int n = 0;
  char k10path[20];
  while (!gRecStopAsk && n < REC_MAX_CHUNKS) {
    n++;
    recChunkPath(n, k10path, nullptr);
    gRecChunkStartMs = millis();
    music.recordSaveToTFCard(k10path, REC_CHUNK_SEC);   // 이 줄이 끝날 때까지 한 조각을 녹음한다
#if !REC_BACKGROUND
    if (recStopWanted()) { gRecStopAsk = true; gRecStopMs = millis(); }
    else { clearScreen(); recorderDraw(); k10.canvas->updateCanvas(); }   // 흐른 시간을 조각마다 고쳐 보여 준다
#endif
  }
  // 멈추기를 누른 때까지만 남긴다. 끝까지 찼으면(최대 길이) 마지막 조각을 통째로 쓴다.
  unsigned long keepMs = 0;
  if (gRecStopAsk && gRecStopMs > gRecChunkStartMs) {
    keepMs = gRecStopMs - gRecChunkStartMs;
    if (keepMs < 300) keepMs = 300;
    if (keepMs >= (unsigned long)REC_CHUNK_SEC * 1000UL) keepMs = 0;
  }
  gRecSavePct = 0;
  gRec = REC_SAVING;
  char out[24];
  snprintf(out, sizeof(out), "/rec_%03d.wav", gRecNum);
  unsigned long secs = 0;
  bool ok = recMerge(n, keepMs, out, secs);
  recRemoveChunks(n);
  gRecLastSec = secs;
  gRecFailed = !ok;
  gRecDone = true;
  gRec = REC_IDLE;
}

#if REC_BACKGROUND
static void recTask(void *) {
  recWork();
  vTaskDelete(NULL);
}
#endif

static void recStart() {
  if (!gSdOk || recBusy()) return;
  gRecNum = recNextNumber();
  recRemoveChunks(REC_MAX_CHUNKS);   // 지난번에 남은 조각이 있으면 지운다
  gRecStopAsk = false;
  gRecFailed = false;
  gRecDone = false;
  gRecStopMs = 0;
  gRecStartMs = millis();
  gRecChunkStartMs = gRecStartMs;
  gRec = REC_ON;
#if REC_BACKGROUND
  if (xTaskCreate(recTask, "rec", 8192, NULL, 1, NULL) != pdPASS) { gRec = REC_IDLE; gRecFailed = true; gRecDone = true; }
#endif
}

static void recStop() {
  if (gRec != REC_ON) return;
  gRecStopMs = millis();
  gRecStopAsk = true;
  gRec = REC_STOPPING;
}

static unsigned long recElapsedSec() {
  unsigned long end = gRec == REC_ON ? millis() : gRecStopMs;
  if (end < gRecStartMs) return 0;
  unsigned long s = (end - gRecStartMs) / 1000UL;
  return s > (unsigned long)REC_MAX_SEC ? (unsigned long)REC_MAX_SEC : s;
}

static String recClock(unsigned long s) { return String((int)(s / 60)) + ":" + two((int)(s % 60)); }

// ---------------------------------------------------------------------
// 화면
// ---------------------------------------------------------------------
static void recorderEnter() {
  if (gSdOk && !recBusy()) gRecCount = recNextNumber() - 1;
  gRecShownSec = gRecShownState = gRecShownPct = -1;
}

static void recorderDraw() {
  drawTag(T("녹음기", "RECORDER"));
  gRecShownState = gRec;
  gRecShownSec = (int)recElapsedSec();
  gRecShownPct = gRecSavePct;
  if (!gSdOk) {
    textCenter(T("메모리 카드 없음", "NO MEMORY CARD"), 120, C_AMBER, 24);
    textCenter(T("카드를 꽂고 다시 켜요", "INSERT CARD AND RESET"), 170, C_GREY, 16);
    return;
  }
  if (gRec == REC_ON) {
    fillCircle(120, 92, 22, C_RED);
    textCenter(T("녹음 중 ", "REC ") + recClock(recElapsedSec()), 136, C_WHITE, 24);
    textCenter(T("A: 멈추기", "A: STOP"), 180, C_WHITE, 16);
    textCenter(T("B: 다른 화면 (녹음은 계속)", "B: OTHER SCREEN (KEEPS REC)"), 204, C_GREY, 16);
    textCenter(T("최대 ", "MAX ") + recClock(REC_MAX_SEC), 236, C_GREY, 16);
    return;
  }
  if (gRec == REC_STOPPING) {
    fillCircle(120, 92, 22, C_AMBER);
    textCenter(T("마무리 중...", "FINISHING..."), 136, C_WHITE, 24);
    textCenter(recClock(recElapsedSec()), 180, C_GREY, 16);
    return;
  }
  if (gRec == REC_SAVING) {
    textCenter(T("저장 중 ", "SAVING ") + String((int)gRecSavePct) + "%", 120, C_WHITE, 24);
    fillRect(40, 170, 160, 8, 0x3A3F48);
    fillRect(40, 170, 160 * (int)gRecSavePct / 100, 8, C_GREEN);
    return;
  }
  fillCircle(120, 80, 18, C_RED);
  textCenter(T("A: 녹음 시작", "A: START REC"), 116, C_WHITE, 24);
  textCenter(T("다시 A를 누르면 멈춰요", "PRESS A AGAIN TO STOP"), 156, C_GREY, 16);
  textCenter(T("저장된 녹음 ", "SAVED FILES: ") + String(max(0, gRecCount)) + T("개", ""), 190, C_GREY, 16);
  if (gRecFailed) textCenter(T("저장하지 못했어요", "SAVE FAILED"), 220, C_AMBER, 16);
  else if (gRecLast.length()) textCenter(gRecLast + " · " + recClock(gRecLastSec), 220, C_GREEN, 16);
}

// 녹음기 화면에 있을 때: 1초마다, 또는 상태가 바뀌면 다시 그린다
static bool recorderTick() {
  if ((int)gRec != gRecShownState) return true;
  if (gRec == REC_ON && (int)recElapsedSec() != gRecShownSec) return true;
  if (gRec == REC_SAVING && (int)gRecSavePct != gRecShownPct) return true;
  return false;
}

// 어느 화면에 있든 본 프로그램이 계속 부른다: 빨간 불, 끝난 녹음 정리
// 돌려주는 값 = 녹음 한 건이 방금 끝났나
static bool recorderBackgroundTick() {
  ledRecording(gRec == REC_ON || gRec == REC_STOPPING);
  if (!gRecDone) return false;
  gRecDone = false;
  if (!gRecFailed) {
    char name[20];
    snprintf(name, sizeof(name), "rec_%03d.wav", gRecNum);
    gRecLast = name;
    gRecCount = gRecNum;
  }
  Serial.printf("[rec] %s %lus\n", gRecFailed ? "failed" : gRecLast.c_str(), (unsigned long)gRecLastSec);
  return true;
}

// A = 녹음 시작 / 멈춤
static void recorderActionA() {
  if (!gSdOk) return;
  if (gRec == REC_IDLE) {
    recStart();
#if !REC_BACKGROUND
    // 뒤에서 못 돌리는 방식: 여기서 끝까지 녹음한다. 조각이 끝날 때마다 A를 눌렀는지 본다.
    ledRecording(true);
    clearScreen(); recorderDraw(); k10.canvas->updateCanvas();
    recWork();
    ledRecording(false);
#endif
  } else if (gRec == REC_ON) {
    recStop();
  }
}
