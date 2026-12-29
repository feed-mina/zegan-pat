// 화면 8 · 카메라 (B 넘기기 맨 끝 화면, 메모리 카드가 있을 때만)
// 이 화면에 있을 때만 카메라 영상이 화면에 보이고, 다른 화면으로 가면 카메라를 끈다.
//   A 짧게 = 사진 한 장 (/photos/0001.bmp …). 찍자마자 재간이 집(server/)이 사진을 보고 설명하고, 나오는 대로 화면에 뜬다
//     설명 화면: A 짧게 = 아래로, 끝에서 누르면 다시 찍기 · A 길게 = 바로 다시 찍기 · B = 다음 화면
//   A 길게 (1.2초 넘게 눌렀다 떼기) = 연속 찍기 시작. SHOT_EVERY_SEC 초마다 한 장씩 (/burst001/0001.bmp …)
//   연속 찍는 중에 A (짧게든 길게든) = 멈추기 · B = 멈추고 다음 화면
//
// K10 은 동영상 파일을 스스로 만들지 못한다. 그래서 연속 사진을 카드에 모으고,
// 컴퓨터에서 이어 붙여 짧은 영상으로 만든다 (README "사진을 영상으로 잇기").
//
// 사진 저장 (2026-12-28): K10 공식 함수 photoSaveToTFCard 는 점 하나(2바이트)씩 카드에 적는다. 240 x 320 = 76800번이라 한 장에 몇 초가 걸렸다.
//   이제는 카메라 그림을 기억 공간에 먼저 옮기고, 한 덩어리(16384바이트)씩 열 번 만에 적는다. 파일 모양(BMP)은 같다.
//   사진이 이상하면 config.h 에 #define SHOT_FAST 0 을 적는다. 예전 공식 함수로 찍는다.
// 녹음기도 같은 카드를 쓰므로, 녹음하는 동안에는 찍지 않는다 (한꺼번에 카드에 쓰면 둘 다 망가질 수 있어서).
#pragma once
#include <img_converters.h>   // fmt2jpg_cb: K10 카메라 묶음의 JPG 만들기

static bool gShotBurst = false;            // 연속 찍는 중
static int gShotBurstDir = 0;              // 지금 연속 찍기 폴더 번호 (burst001 → 1)
static int gShotBurstCount = 0;            // 이번 연속 찍기에서 찍은 장수
static unsigned long gShotNextAt = 0;      // 다음 장을 찍을 시각
static int gShotSingleCount = -1;          // /photos 에 있는 사진 수 (-1 = 아직 안 셈)
static int gShotBurstDirs = -1;            // 카드에 있는 burst 폴더 수 (-1 = 아직 안 셈)
static int gShotFailRow = 0;               // 연달아 실패한 수
static uint32_t gShotLastSize = 0;         // 마지막 사진 파일 크기 (남은 장수 어림용)
static String gShotMsg = "";               // 잠깐 보여 줄 한 줄
static uint32_t gShotMsgColor = 0xFFFFFF;
static unsigned long gShotMsgUntil = 0;
static bool gShotSaving = false;           // 지금 저장 중 (화면에 "찰칵")

#ifndef PHOTO_UPLOAD
#define PHOTO_UPLOAD 1
#endif
#ifndef PHOTO_EXPLAIN
#define PHOTO_EXPLAIN 1        // 1 = 한 장 찍을 때마다 설명을 받는다 (사진이 내 서버를 거쳐 구글로 간다) · 0 = 찍기만
#endif
#ifndef SHOT_FAST
#define SHOT_FAST 1            // 1 = 한 번에 적기 · 0 = 예전 공식 함수
#endif
#ifndef SHOT_JPG
#define SHOT_JPG 85            // 서버에 보낼 때 JPG 로 줄이는 정도 (1~100, 클수록 또렷하고 크다) · 0 = 줄이지 않고 BMP 그대로
#endif
#ifndef SHOT_READ_SEC
#define SHOT_READ_SEC 120      // 설명을 읽는 동안 이만큼(초)은 버튼을 안 눌러도 표정 화면으로 돌아가지 않는다
#endif

static bool shotEnabled() { return USE_CAMERA_SHOT && HAS_SD_CARD; }

// ---------------------------------------------------------------------
// 찍기: 카메라 그림을 BMP 모양으로 기억 공간에 옮겨 둔다. 카드에 적기와 서버에 보내기가 이것을 같이 쓴다
// ---------------------------------------------------------------------
extern QueueHandle_t xQueueCamer;       // K10 카메라가 새 그림을 놓는 곳 (K10 공식 묶음에 있다)
extern SemaphoreHandle_t xSPIlMutex;    // K10 공식 저장·녹음 함수가 카드에 적을 때 잡는 자물쇠
static const int SHOT_W = CAM_PIC_W, SHOT_H = CAM_PIC_H, SHOT_HEAD = 66;
static const size_t SHOT_BYTES = SHOT_HEAD + (size_t)SHOT_W * SHOT_H * 2;
static uint8_t *gShotBmp = nullptr;

static void shotHead() {
  memset(gShotBmp, 0, SHOT_HEAD);
  auto put = [](int at, uint32_t v, int n) { for (int i = 0; i < n; i++) gShotBmp[at + i] = (uint8_t)(v >> (8 * i)); };
  put(0, 0x4D42, 2); put(2, SHOT_BYTES, 4); put(10, SHOT_HEAD, 4); put(14, 40, 4);
  put(18, SHOT_W, 4); put(22, SHOT_H, 4); put(26, 1, 2); put(28, 16, 2); put(30, 3, 4); put(34, SHOT_BYTES - SHOT_HEAD, 4);
  put(54, 0xF800, 4); put(58, 0x07E0, 4); put(62, 0x001F, 4);
}

// 다음 그림 한 장을 받아 옮긴다. 그림을 기다리는 동안만 순서를 앞으로 당긴다.
// 안 그러면 새 그림이 올 때마다 화면에 영상을 그리는 일꾼(순서 5)이 먼저 가져간다.
static bool shotGrab() {
  if (!gShotBmp) gShotBmp = (uint8_t *)heap_caps_malloc(SHOT_BYTES, MALLOC_CAP_SPIRAM);
  if (!gShotBmp || !xQueueCamer) return false;
  UBaseType_t was = uxTaskPriorityGet(NULL);
  vTaskPrioritySet(NULL, 6);
  camera_fb_t *f = nullptr;
  bool ok = xQueueReceive(xQueueCamer, &f, pdMS_TO_TICKS(1500)) == pdTRUE && f;
  if (ok) {
    ok = (int)f->width == SHOT_W && (int)f->height == SHOT_H && f->len >= SHOT_BYTES - SHOT_HEAD;
    if (ok) {
      shotHead();
      for (int y = 0; y < SHOT_H; y++) {                    // BMP 는 아래 줄부터 적고, 두 바이트의 앞뒤가 카메라와 반대다
        const uint8_t *from = f->buf + (SHOT_H - 1 - y) * SHOT_W * 2;
        uint8_t *to = gShotBmp + SHOT_HEAD + y * SHOT_W * 2;
        for (int x = 0; x < SHOT_W * 2; x += 2) { to[x] = from[x + 1]; to[x + 1] = from[x]; }
      }
    }
    esp_camera_fb_return(f);                                // 카메라에 그릇을 돌려준다 (안 돌려주면 영상이 멈춘다)
  }
  vTaskPrioritySet(NULL, was);
  return ok;
}

static bool shotWrite(const char *sdPath) {
  File f = SD.open(sdPath, FILE_WRITE);
  if (!f) return false;
  size_t done = 0;
  while (done < SHOT_BYTES) {
    size_t n = min((size_t)16384, SHOT_BYTES - done);
    xSemaphoreTake(xSPIlMutex, portMAX_DELAY);
    size_t wrote = f.write(gShotBmp + done, n);
    xSemaphoreGive(xSPIlMutex);
    if (wrote != n) break;
    done += n;
  }
  f.close();
  return done == SHOT_BYTES;
}

// 예전 공식 함수로 찍고, 보낼 수 있게 파일을 기억 공간에 읽어 둔다
static bool shotOldWay(const char *sdPath) {
  String k10Path = String("S:") + sdPath;
  k10.photoSaveToTFCard(k10Path.c_str());
  if (!gShotBmp) gShotBmp = (uint8_t *)heap_caps_malloc(SHOT_BYTES, MALLOC_CAP_SPIRAM);
  File f = SD.open(sdPath, FILE_READ);
  if (!f) return false;
  bool ok = gShotBmp && f.size() == SHOT_BYTES && f.read(gShotBmp, SHOT_BYTES) == SHOT_BYTES;
  f.close();
  return ok;
}

// ---------------------------------------------------------------------
// 보내고 설명 받기: 뒤에서 따로 돈다. 그래서 화면이 멈추지 않고, 글이 나오는 대로 보인다
//   POST /photo?ask=1 → 번호표 → GET /ask/<번호표>?page=0 … 글이 늘 때마다 그 쪽의 그림을 받는다 (글자는 서버가 그린다)
// ---------------------------------------------------------------------
static const int ASK_PAGES = 8;                             // server/explain.py 의 MAX_PAGES 와 같아야 한다
static volatile bool gEyeTask = false;                      // 일꾼이 아직 있나
static volatile bool gEyeStop = false;                      // 그만두라고 했나
static volatile bool gEyeDone = false;                      // 다 받았나 (안 됐을 때도)
static volatile bool gEyeWant = false;                      // 설명까지 받나 (아니면 사진첩에 올리기만)
static volatile int gEyeReady = 0;                          // 받은 쪽 수
static volatile uint32_t gEyeVer = 0;                       // 받은 것이 바뀔 때마다 1씩 는다
static volatile int gEyeKept = -1;                          // 사진첩에 담겼나 (-1 = 아직 모름)
static char gEyeWhy[16] = "";                               // 안 된 까닭. gEyeDone 을 켜기 전에 적는다
static uint8_t *gEyePic[ASK_PAGES] = { nullptr }, *gEyeSpare = nullptr;
static SemaphoreHandle_t gEyeLock = nullptr;                // 그림을 바꿔 끼우는 순간과 그리는 순간이 겹치지 않게
static bool gEyeView = false;                               // 지금 설명 화면인가 (본 프로그램만 쓴다)
static int gEyePage = 0;
static uint32_t gEyeSeen = 0;
static unsigned long gEyeLookAt = 0;                        // 마지막으로 새 글이 오거나 버튼을 누른 때

static bool shotNetBusy() { return gEyeTask; }
static bool shotNetClosing() { return gEyeTask && gEyeStop; }
static bool shotBusy() { return gShotBurst || (gEyeView && (!gEyeDone || millis() - gEyeLookAt < (unsigned long)SHOT_READ_SEC * 1000UL)); }

// 보내기 전에 JPG 로 줄인다 (2026-12-29 실물: BMP 153KB 를 보내는 데 2.7초). 카드에는 예전처럼 BMP 로 남는다.
// 줄이는 함수는 K10 카메라 묶음(esp32-camera)에 들어 있다. 위 줄부터, 두 바이트의 앞뒤는 카메라가 준 모양으로 되돌려 넣는다.
struct ShotJpg { uint8_t *to; size_t room, size; bool full; };
static size_t shotJpgPut(void *arg, size_t, const void *data, size_t len) {
  ShotJpg *j = (ShotJpg *)arg;
  if (!data || !len) return 0;                              // 끝났다는 알림
  if (j->size + len > j->room) { j->full = true; return 0; }
  memcpy(j->to + j->size, data, len);
  j->size += len;
  return len;
}

static size_t shotJpg(uint8_t *to, size_t room) {
  size_t bytes = (size_t)SHOT_W * SHOT_H * 2;
  uint8_t *pic = (uint8_t *)heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM);
  if (!pic) return 0;
  for (int y = 0; y < SHOT_H; y++) {
    const uint8_t *from = gShotBmp + SHOT_HEAD + (SHOT_H - 1 - y) * SHOT_W * 2;
    uint8_t *line = pic + y * SHOT_W * 2;
    for (int x = 0; x < SHOT_W * 2; x += 2) { line[x] = from[x + 1]; line[x + 1] = from[x]; }
  }
  ShotJpg j = { to, room, 0, false };
  bool ok = fmt2jpg_cb(pic, bytes, SHOT_W, SHOT_H, PIXFORMAT_RGB565, SHOT_JPG, shotJpgPut, &j);
  heap_caps_free(pic);
  return ok && !j.full ? j.size : 0;
}

static void eyeWhy(const String &why) { strncpy(gEyeWhy, why.c_str(), sizeof(gEyeWhy) - 1); gEyeWhy[sizeof(gEyeWhy) - 1] = 0; }

static void eyeTalk() {
  static const char *KEEP[] = { "X-Ver", "X-Pages", "X-Done", "X-Why" };
  unsigned long t0 = millis();
  WiFiClientSecure safe;
  HTTPClient http;
  http.setReuse(true);
  http.collectHeaders(KEEP, 4);
  const size_t room = 96 * 1024;
  uint8_t *jpg = SHOT_JPG ? (uint8_t *)heap_caps_malloc(room, MALLOC_CAP_SPIRAM) : nullptr;
  size_t small = jpg ? shotJpg(jpg, room) : 0;              // 0 = 줄이지 못했다. 그러면 BMP 그대로 보낸다
  if (small) Serial.printf("[shot] jpg %uB at %lums\n", (unsigned)small, millis() - t0);
  int code = 0;
  String body = "", id = "";
  for (int turn = small ? 0 : 1; turn < 2; turn++) {
    homeBegin(http, safe, String("/photo?ask=") + (gEyeWant ? "1" : "0") + "&keep=" + (PHOTO_UPLOAD ? "1" : "0"), 30000);
    http.addHeader("Content-Type", turn ? "image/bmp" : "image/jpeg");
    IpSound photo(turn ? gShotBmp : jpg, turn ? SHOT_BYTES : small);      // 1460바이트씩 나눠 보낸다 (screen9_interp.h)
    code = http.sendRequest("POST", &photo, turn ? SHOT_BYTES : small);
    body = code > 0 ? http.getString() : String("");
    http.end();
    if (code != 400) break;                                 // 400 = JPG 를 모르는 옛 서버. BMP 로 한 번 더 보낸다
  }
  if (jpg) heap_caps_free(jpg);
  unsigned long sentMs = millis() - t0;
  Serial.printf("[shot] sent %d at %lums\n", code, sentMs);
  JsonDocument doc;
  bool json = !deserializeJson(doc, body.c_str(), body.length());
  gEyeKept = code == 200 || code == 202 ? (int)(doc["kept"] | true) : 0;
  if (json && code == 202) id = (const char *)(doc["id"] | "");
  if (gEyeWant && !id.length()) {
    String why = json ? (const char *)(doc["why"] | "") : "";
    eyeWhy(why.length() ? why : code == 200 ? String("old") : code <= 0 ? String("lost") : String(code));
  }

  int page = 0, miss = 0;
  String have = "0";
  bool first = true;
  while (id.length() && !gEyeStop) {
    if (millis() - t0 > 120000UL) { eyeWhy("lost"); break; }
    homeBegin(http, safe, "/ask/" + id + "?page=" + String(page) + "&have=" + have + "&wait=2" + (sentMs ? "&sent=" + String(sentMs) : String("")), 10000);
    sentMs = 0;                                             // 보내는 데 걸린 시간은 한 번만 알린다 (서버 기록에 남는다)
    int got = http.GET();
    if (got == 200) {
      bool ok = true;
      if (http.getSize() == IP_BYTES) {
        ok = ipTakePicture(http, gEyeSpare);
        if (ok) {
          have = http.header("X-Ver");
          xSemaphoreTake(gEyeLock, portMAX_DELAY);
          uint8_t *t = gEyePic[page]; gEyePic[page] = gEyeSpare; gEyeSpare = t;
          if (gEyeReady < page + 1) gEyeReady = page + 1;
          xSemaphoreGive(gEyeLock);
          gEyeVer = gEyeVer + 1;
          if (first) { first = false; Serial.printf("[shot] first words at %lums\n", millis() - t0); }
        }
      }
      int pages = http.header("X-Pages").toInt();
      bool done = http.header("X-Done") == "1";
      if (ok && done) eyeWhy(http.header("X-Why"));
      http.end();
      if (!ok) { safe.stop(); if (++miss >= 4) { eyeWhy("lost"); break; } continue; }
      miss = 0;
      if (pages > page + 1 && page + 1 < ASK_PAGES) { page++; have = "0"; }     // 이 쪽은 다 찼다
      else if (done) break;
      else delay(60);
      continue;
    }
    http.end();
    if (got > 0 && got != 502 && got != 504) { eyeWhy(String(got)); break; }
    safe.stop();
    if (++miss >= 4) { eyeWhy("lost"); break; }
    delay(300 * miss);
  }
  http.setReuse(false);
  http.end();
  safe.stop();
  Serial.printf("[shot] done at %lums, pages %d, why %s\n", millis() - t0, (int)gEyeReady, gEyeWhy);
}

static void eyeTask(void *) {
  eyeTalk();               // 일꾼을 끝내기 전에 연결과 글자들을 모두 치우려고 함수를 따로 뒀다
  __sync_synchronize();
  gEyeDone = true;
  gEyeVer = gEyeVer + 1;
  gEyeTask = false;
  vTaskDelete(NULL);
}

static void eyeReset(bool want) {
  gEyeStop = gEyeDone = false;
  gEyeWant = want;
  gEyeReady = 0;
  gEyeKept = -1;
  gEyeWhy[0] = 0;
  gEyePage = 0;
  gEyeLookAt = millis();
  gEyeSeen = gEyeVer;
}

static bool eyeStart(bool want) {
  if (want) {
    if (!gEyeLock) gEyeLock = xSemaphoreCreateMutex();
    if (!gEyeSpare) gEyeSpare = (uint8_t *)heap_caps_malloc(IP_BYTES, MALLOC_CAP_SPIRAM);
    bool room = gEyeLock && gEyeSpare;
    for (int i = 0; i < ASK_PAGES && room; i++) {
      if (!gEyePic[i]) gEyePic[i] = (uint8_t *)heap_caps_malloc(IP_BYTES, MALLOC_CAP_SPIRAM);
      room = gEyePic[i] != nullptr;
    }
    if (!room) return false;
  }
  netWaitAsk();            // 뒤에서 노래를 묻는 중이면 끝나기를 기다린다 (보안 연결이 겹치지 않게)
  gEyeTask = true;
  if (xTaskCreatePinnedToCore(eyeTask, "eye", 12 * 1024, nullptr, 1, nullptr, 0) == pdPASS) return true;
  gEyeTask = false;
  return false;
}

static String eyeReason() {
  String w = gEyeWhy;
  if (w == "no_key") return "서버에 구글 열쇠를 넣어 주세요";
  if (w == "key") return "구글 열쇠가 맞지 않아요";
  if (w == "quota") return "오늘 무료로 쓸 양을 다 썼어요";
  if (w == "no_free") return "이 구글 열쇠는 무료로 쓸 수 없어요";
  if (w == "place") return "서버가 있는 나라에서는 구글 AI가 안 돼요";
  if (w == "busy") return "구글이 바빠요. 조금 뒤에 다시 찍어 주세요";
  if (w == "blank") return "설명을 만들지 못했어요. 다시 찍어 주세요";
  if (w == "old" || w == "404") return "재간이 집을 새 버전으로 올려 주세요";
  if (w == "401") return "암호(PET_TOKEN)가 달라요";
  if (w == "lost") return "서버와 연결이 끊겼어요";
  if (w == "memory") return "기억 공간이 모자라요. 껐다 켜 주세요";
  if (w == "wifi") return "와이파이가 없어서 설명은 못 받아요";
  if (w == "model" || w == "google") return "구글 AI가 대답하지 않아요";
  return String("서버 오류 ") + w;
}

static void eyeClose() {
  gEyeStop = true;
  gEyeView = false;
  led(0x000000);
}

static void shotSay(const String &s, uint32_t color, unsigned long ms = 2500) {
  gShotMsg = s;
  gShotMsgColor = color;
  gShotMsgUntil = millis() + ms;
}

// 1 부터 차례로 붙인 이름 중 비어 있는 첫 번호를 찾는다. 하나씩 다 묻지 않고 반씩 좁혀서 찾는다 (사진이 수백 장이어도 빠르게).
// fmt 는 "/photos/%04d.bmp" 처럼 번호 자리가 하나인 모양
static int shotFirstFree(const char *fmt, int maxN) {
  char p[32];
  int lo = 0, hi = 1;   // lo = 있는 것이 확실한 번호 (0 = 아무것도 없음), hi = 살펴볼 번호
  while (hi <= maxN) {
    snprintf(p, sizeof(p), fmt, hi);
    if (!SD.exists(p)) break;
    lo = hi;
    hi *= 2;
  }
  if (hi > maxN) hi = maxN + 1;
  while (hi - lo > 1) {   // lo 는 있음, hi 는 없음
    int mid = (lo + hi) / 2;
    snprintf(p, sizeof(p), fmt, mid);
    if (SD.exists(p)) lo = mid; else hi = mid;
  }
  return lo + 1;
}

static void shotCountFiles() {
  if (!gSdOk) return;
  if (gShotSingleCount < 0) gShotSingleCount = shotFirstFree("/photos/%04d.bmp", 9999) - 1;
  if (gShotBurstDirs < 0) gShotBurstDirs = shotFirstFree("/burst%03d", 999) - 1;
}

// 카드에 남은 자리 (MB). 모르면 -1
static long shotFreeMb() {
  if (!gSdOk) return -1;
  uint64_t total = SD.totalBytes(), used = SD.usedBytes();
  if (total == 0 || used > total) return -1;
  return (long)((total - used) / (1024ULL * 1024ULL));
}

// 찍은 것을 카드에 적는다. dir = "/photos" 또는 "/burst001", n = 파일 번호. 성공하면 true
static bool shotStore(const char *dir, int n) {
  char sdPath[40];
  snprintf(sdPath, sizeof(sdPath), "%s/%04d.bmp", dir, n);
  if (!SD.exists(dir)) SD.mkdir(dir);
  unsigned long t0 = millis();
  bool ok = SHOT_FAST ? shotWrite(sdPath) : shotOldWay(sdPath);
  if (ok) { gShotLastSize = SHOT_BYTES; gShotFailRow = 0; } else gShotFailRow++;
  Serial.printf("[shot] %s %s %lums %luB\n", ok ? "saved" : "FAILED", sdPath, millis() - t0, (unsigned long)gShotLastSize);
  return ok;
}

// 카메라에서 한 장 받는다 (예전 방식은 찍기와 적기가 한 함수라 shotStore 가 한다)
static bool shotTake() {
  if (SHOT_FLASH) { led(0xFFFFFF); delay(150); }
  bool ok = SHOT_FAST ? shotGrab() : true;
  if (SHOT_FLASH) led(0x000000);
  if (!ok) { gShotFailRow++; Serial.println("[shot] FAILED: no picture from camera"); }
  return ok;
}

// "찰칵" 을 먼저 그려 보여 준 뒤 저장한다 (저장하는 동안은 화면이 멈춰 있으므로)
static void drawCurrent();   // 본 프로그램에 있다: 지금 화면을 다시 그린다
static void shotShowSaving() {
  gShotSaving = true;
  fillRect(0, SCR_H - 76, SCR_W, 76, C_BG);
  textCenter(T("찰칵! 저장 중...", "SNAP! SAVING..."), SCR_H - 60, C_YEL, 24);
  showCanvas();
}

static bool shotBlockedByRec() {
  if (!recBusy()) return false;
  shotSay(T("녹음 중이라 못 찍어요", "RECORDING - CAN'T SHOOT"), C_AMBER);
  return true;
}

static void shotSingle() {
  if (!gSdOk) return;
  if (shotBlockedByRec()) return;
  shotCountFiles();
  int n = gShotSingleCount + 1;
  if (n > 9999) { shotSay(T("사진이 너무 많아요", "TOO MANY PHOTOS"), C_AMBER); return; }
  if (shotNetBusy()) {                                      // 앞 사진을 아직 보내는 중이면 끝나기를 잠깐 기다린다 (같은 자리를 쓴다)
    gEyeStop = true;
    unsigned long t0 = millis();
    while (shotNetBusy() && millis() - t0 < 4000) delay(20);
    if (shotNetBusy()) { shotSay(T("앞 사진을 보내고 있어요", "STILL SENDING"), C_AMBER); return; }
  }
  if (!SHOT_FAST) shotShowSaving();                         // 예전 방식은 몇 초 멈춰 있으므로 먼저 알린다
  if (!shotTake()) { shotSay(T("카메라가 대답하지 않아요", "NO CAMERA"), C_AMBER); return; }
  bool saved = false;
  if (!SHOT_FAST) saved = shotStore("/photos", n);
  bool want = PHOTO_EXPLAIN && fbOn() && homeSet();
  bool ready = SHOT_FAST || saved;                          // 보낼 그림이 기억 공간에 있나
  if (want && ready) {                                      // 설명 화면으로: 방금 찍은 사진을 멈춰 보여 주면서 먼저 보내기 시작한다
    eyeReset(true);
    gEyeView = true;
    if (!gWifiOk) { eyeWhy("wifi"); gEyeDone = true; }
    led(gEyeDone ? 0x000000 : C_PURPLE);
    drawCurrent();
    if (!gEyeDone && !eyeStart(true)) { eyeWhy("memory"); gEyeDone = true; led(0x000000); }
  } else if (PHOTO_UPLOAD && ready && homeSet() && gWifiOk) {
    eyeReset(false);
    eyeStart(false);
  }
  if (SHOT_FAST) saved = shotStore("/photos", n);           // 보내는 동안 카드에 적는다
  if (saved) gShotSingleCount = n;
  beep(1568);   // 한 장 찍을 때만 "삑" (연속 찍기는 조용히)
  char name[24];
  snprintf(name, sizeof(name), "photos/%04d.bmp", n);
  if (saved) shotSay(String(T("저장했어요 ", "SAVED ")) + name, C_GREEN);
  else shotSay(T("카드에 저장하지 못했어요", "SAVE FAILED"), C_AMBER, 8000);
  gShotSaving = false;
}

static void shotBurstStop(const char *why) {
  if (!gShotBurst) return;
  gShotBurst = false;
  Serial.printf("[shot] burst %03d stop (%s) %d shots\n", gShotBurstDir, why, gShotBurstCount);
  char s[48];
  snprintf(s, sizeof(s), "burst%03d · ", gShotBurstDir);
  shotSay(String(s) + String(gShotBurstCount) + T("장 저장", " SHOTS"), gShotBurstCount > 0 ? C_GREEN : C_AMBER, 4000);
}

static void shotBurstStart() {
  if (!gSdOk || gShotBurst) return;
  if (shotBlockedByRec()) return;
  if (shotNetBusy()) { shotSay(T("앞 사진을 보내고 있어요", "STILL SENDING"), C_AMBER); return; }
  shotCountFiles();
  int d = gShotBurstDirs + 1;
  if (d > 999) { shotSay(T("연속 폴더가 너무 많아요", "TOO MANY FOLDERS"), C_AMBER); return; }
  char dir[16];
  snprintf(dir, sizeof(dir), "/burst%03d", d);
  if (!SD.mkdir(dir) && !SD.exists(dir)) { shotSay(T("폴더를 못 만들었어요", "MKDIR FAILED"), C_AMBER); return; }
  gShotBurstDirs = d;
  gShotBurstDir = d;
  gShotBurstCount = 0;
  gShotFailRow = 0;
  gShotBurst = true;
  gShotNextAt = millis();   // 바로 첫 장
  Serial.printf("[shot] burst %03d start\n", d);
}

// ---------------------------------------------------------------------
// 화면 (본 프로그램이 부른다)
// ---------------------------------------------------------------------
static void cameraEnter() {
  gEyeView = false;
  gShotSaving = false;
  gShotMsgUntil = 0;
  shotCountFiles();
}

// 다른 화면으로 갈 때: 연속 찍기를 멈춘다 (카메라 끄기는 본 프로그램의 camPause 가 한다)
static void cameraLeave() {
  shotBurstStop("leave");
  if (gEyeView || gEyeTask) eyeClose();
  gShotSaving = false;
}

// 카메라 영상을 켜 둘까 (그림판 가운데를 비워 두고 뒤의 영상이 보이게 한다)
static bool cameraWantsVideo() { return gSdOk && !gEyeView; }

// 방금 찍은 사진을 멈춘 그림으로 (영상이 보이던 자리에 그대로)
static void eyeDrawPhoto() {
#if FB_USED
  if (!gShotBmp) return;
  for (int y = CAM_TOP_H; y < SCR_H - CAM_BOTTOM_H; y++) {
    const uint8_t *from = gShotBmp + SHOT_HEAD + (SHOT_H - 1 - y) * SHOT_W * 2;
    uint8_t *to = (uint8_t *)(gFb + y * SCR_W);
    for (int x = 0; x < SHOT_W * 2; x += 2) { to[x] = from[x + 1]; to[x + 1] = from[x]; }   // 카메라가 준 모양으로 되돌린다
  }
  fbTouch(CAM_TOP_H, SCR_H - CAM_BOTTOM_H);
#endif
}

static void eyeDraw() {
  drawTag(T("설명", "ANSWER"));
  bool msg = gShotMsgUntil && millis() < gShotMsgUntil && gShotMsgColor == C_AMBER;   // 카드에 저장하지 못했을 때만 알린다
  bool done = gEyeDone;
  int ready = gEyeReady;
  if (ready == 0) {
    eyeDrawPhoto();
    if (done) {
      String rows[2];
      int n = lyrWrap(gEyeWhy[0] ? eyeReason() : String("설명을 받지 못했어요"), rows, 2);
      for (int i = 0; i < n; i++) textCenter(rows[i], SCR_H - 75 + i * 19, C_AMBER, 16);
      textCenter("A: 다시 찍기", SCR_H - 36, C_GREY, 16);
    } else {
      textCenter("사진을 보고 있어요", SCR_H - 68, C_PURPLE, 16);
      textCenter(msg ? gShotMsg : String("A 길게: 다시 찍기"), SCR_H - 44, msg ? C_AMBER : C_GREY, 16);
    }
    return;
  }
  if (gEyePage >= ready) gEyePage = ready - 1;
  textCenterAt(String(gEyePage + 1) + "/" + String(ready) + (done ? "" : "+"), SCR_W - 28, 6, C_GREY, 16);
  xSemaphoreTake(gEyeLock, portMAX_DELAY);
  ipDrawPicture(gEyePic[gEyePage], 34, IP_TOP + IP_BOTTOM, 0, C_WHITE);
  xSemaphoreGive(gEyeLock);
  String foot = gEyePage + 1 < ready ? "A: 아래로" : !done ? "설명하고 있어요..." : gEyeWhy[0] ? "말하다 끊겼어요 · A: 다시 찍기" : "A: 다시 찍기";
  textCenter(msg ? gShotMsg : foot, 268, msg ? C_AMBER : gEyePage + 1 < ready ? C_YEL : C_GREY, 16);
}

// 본 프로그램은 이 화면에서는 그림판을 검게 칠하지 않고 투명하게만 지운 뒤 부른다.
// 위·아래 띠만 검게 칠하고 가운데는 비워 둬서 카메라 영상이 보인다.
static void cameraDraw() {
  if (!gSdOk) {
    fillRect(0, 0, SCR_W, SCR_H, C_BG);
    drawTag(T("카메라", "CAMERA"));
    textCenter(T("메모리 카드 없음", "NO MEMORY CARD"), 120, C_AMBER, 24);
    textCenter(T("카드를 꽂고 다시 켜요", "INSERT CARD AND RESET"), 170, C_GREY, 16);
    return;
  }
  if (gEyeView) { eyeDraw(); return; }
  // 위 띠
  fillRect(0, 0, SCR_W, 30, C_BG);
  drawTag(T("카메라", "CAMERA"));
  if (gShotBurst) {
    fillCircle(SCR_W - 70, 14, 5, C_RED);
    text(String(gShotBurstCount) + T("장", ""), SCR_W - 60, 6, C_WHITE, 16);
  } else {
    long mb = shotFreeMb();
    if (mb >= 0) {
      String room = gShotLastSize > 0 ? String(T("약 ", "~")) + String((long)((uint64_t)mb * 1024ULL * 1024ULL / gShotLastSize)) + T("장 더", " LEFT")
                                      : String(mb) + "MB";
      text(room, SCR_W - 8 - textWidth(room, 16), 6, C_GREY, 16);
    }
  }
  // 아래 띠
  fillRect(0, SCR_H - 76, SCR_W, 76, C_BG);
  bool msg = gShotMsgUntil && millis() < gShotMsgUntil;
  if (gShotBurst) {
    textCenter(T("연속 찍는 중", "BURST ON"), SCR_H - 70, C_RED, 16);
    textCenter(T("A: 멈추기", "A: STOP"), SCR_H - 48, C_WHITE, 16);
  } else {
    textCenter(T("A: 한 장  ·  A 길게: 연속", "A: PHOTO  A HOLD: BURST"), SCR_H - 70, C_WHITE, 16);
    String cnt = String(T("사진 ", "PHOTOS ")) + String(max(0, gShotSingleCount)) + T("장 · 연속 ", " BURSTS ") + String(max(0, gShotBurstDirs)) + T("개", "");
    if (!msg) textCenter(cnt, SCR_H - 48, C_GREY, 16);
  }
  if (msg && !gShotBurst) textCenter(gShotMsg, SCR_H - 48, gShotMsgColor, 16);
}

// 이 화면에 있을 때 매 바퀴: 새 설명이 왔으면 다시 그리고, 연속 찍기 차례가 되면 한 장 찍는다. 다시 그려야 하면 true
static bool cameraTick() {
  unsigned long now = millis();
  bool redraw = false;
  if (gShotMsgUntil && now >= gShotMsgUntil) { gShotMsgUntil = 0; redraw = true; }
  if (gEyeSeen != gEyeVer) {                                // 새 글이 왔다 (설명을 안 받을 때는 올리기가 끝났다)
    gEyeSeen = gEyeVer;
    gEyeLookAt = now;
    if (gEyeView && gEyeDone) led(0x000000);
    if (!gEyeWant && gEyeDone) shotSay(gEyeKept > 0 ? T("사진첩에 올렸어요!", "IN THE ALBUM!") : T("카드에만 저장했어요", "SAVED ON CARD ONLY"), gEyeKept > 0 ? C_GREEN : C_AMBER);
    redraw = true;
  }
  if (!gShotBurst) return redraw;
  if (recBusy()) { shotBurstStop("rec"); return true; }
  if ((long)(now - gShotNextAt) < 0) return redraw;
  gShotNextAt = now + (unsigned long)SHOT_EVERY_SEC * 1000UL;   // 다음 장은 이번 장을 "시작한" 때부터 센다
  char dir[16];
  snprintf(dir, sizeof(dir), "/burst%03d", gShotBurstDir);
  shotShowSaving();
  if (shotTake() && shotStore(dir, gShotBurstCount + 1)) gShotBurstCount++;
  gShotSaving = false;
  if (gShotFailRow >= 3) { shotBurstStop("fail"); shotSay(T("저장이 계속 안 돼요", "SAVE KEEPS FAILING"), C_AMBER, 4000); }
  else if (gShotBurstCount >= SHOT_MAX) shotBurstStop("max");
  else if (shotFreeMb() >= 0 && shotFreeMb() < 20) { shotBurstStop("full"); shotSay(T("카드가 거의 찼어요", "CARD ALMOST FULL"), C_AMBER, 4000); }
  return true;
}

// A 짧게: 연속 찍는 중이면 멈추고, 아니면 한 장
static void cameraActionA() {
  if (gEyeView) {
    gEyeLookAt = millis();
    if (gEyePage + 1 < gEyeReady) gEyePage++;
    else if (gEyeDone) eyeClose();                          // 끝까지 읽었다: 다시 찍기
  }
  else if (gShotBurst) shotBurstStop("button");
  else shotSingle();
}

// A 길게: 연속 찍기 시작 · 찍는 중이면 멈추기
static void cameraHoldA() {
  if (gEyeView) eyeClose();
  else if (gShotBurst) shotBurstStop("button");
  else shotBurstStart();
}
