// 화면 · 실시간 통역 자막 (2026-12-23)
// A = 시작. 켜져 있는 동안 듣는 소리를 재간이 집(server/)으로 계속 보내고, 돌아온 자막 그림을 띄운다.
//   위 = 들은 말 한 문장, 아래(노랑) = 옮긴 말 한 문장
//   A 짧게 = 방향 바꾸기 (외국어 → 한국어 ↔ 한국어 → 외국어) · A 길게 = 상대 말 고르기 · B = 끝내고 다음 화면
//   고르기 목록: A 짧게 = 아래로 · A 길게 = 이 말로 · B = 그냥 닫기. 고른 말은 껐다 켜도 남는다
// 메모리 카드는 쓰지 않는다. 듣는 일꾼(소리를 담는다)과 보내는 일꾼(서버와 주고받는다)이 뒤에서 따로 돈다.
// 글자는 서버가 그림으로 그려 보내서, 재간이 글꼴에 없는 일본어·중국어도 보인다.
#pragma once
#include <Preferences.h>

#ifndef USE_INTERP
#define USE_INTERP 1
#endif
#ifndef INTERP_LANG_LIST
#define INTERP_LANG_LIST { \
  { "en", "영어" }, { "ja", "일본어" }, { "zh-Hans", "중국어" }, { "zh-Hant", "중국어(대만)" }, \
  { "th", "태국어" }, { "vi", "베트남어" }, { "es", "스페인어" }, { "fr", "프랑스어" }, \
  { "de", "독일어" }, { "it", "이탈리아어" }, { "pt-BR", "포르투갈어" }, { "ru", "러시아어" }, \
  { "id", "인도네시아어" }, { "ms", "말레이어" }, { "fil", "필리핀어" }, { "mn", "몽골어" }, \
  { "tr", "튀르키예어" }, { "hi", "힌디어" }, { "ar", "아랍어" }, { "km", "캄보디아어" } }
#endif
#ifndef INTERP_IDLE_SEC
#define INTERP_IDLE_SEC 180
#endif

struct IpLang { const char *code, *name; };
static const IpLang IP_LANGS[] = INTERP_LANG_LIST;
static const int IP_LANG_N = sizeof(IP_LANGS) / sizeof(IP_LANGS[0]);

static const int IP_W = 240, IP_TOP = 100, IP_BOTTOM = 124;               // 서버(interp.py)의 그림 크기와 같아야 한다
static const int IP_BYTES = IP_W * (IP_TOP + IP_BOTTOM) / 4;               // 점 하나에 2비트
static const uint32_t IP_RATE = 16000, IP_RING = IP_RATE * 8;              // 소리를 8초까지 담아 둔다

static volatile bool gIpRun = false;                       // 켜져 있나
static volatile bool gIpMic = false, gIpNet = false;       // 일꾼이 아직 있나
static volatile bool gIpReady = false;                     // 구글까지 이어졌나
static volatile bool gIpNew = false;                       // 새 그림이 와 있나 (true 인 동안에는 본 프로그램만 그림을 만진다)
static volatile uint32_t gIpTurn = 0;                      // 방향이나 말이 바뀔 때마다 1씩 는다
static volatile uint32_t gIpGotTurn = 0;                   // 받은 그림이 몇 번째 차례의 것인가
static volatile uint32_t gIpHead = 0, gIpTail = 0;         // 담은 곳 · 보낸 곳 (계속 늘어난다)
static volatile int gIpDir = 0, gIpLang = 0;               // 방향 0 = 외국어 → 한국어 · 1 = 한국어 → 외국어
static char gIpWhy[24] = "";                               // 보내는 일꾼이 멈춘 까닭. gIpFailed 를 켜기 전에 적는다
static volatile bool gIpFailed = false;
static int16_t *gIpRing = nullptr, *gIpSend = nullptr;
static uint8_t *gIpGot = nullptr, *gIpShow = nullptr;      // 받은 그림 · 보여 주는 그림
static bool gIpHas = false;                                // 보여 줄 그림이 있나
static String gIpMsg = "";                                 // 멈춘 뒤에 띄울 글
static unsigned long gIpHeardAt = 0;                       // 마지막으로 자막이 바뀐 때
static bool gIpShownReady = false;
static int gIpPick = -1;                                   // 고르기 목록에서 짚은 줄 (-1 = 목록이 닫힘)

static String ipDirName(int dir) {
  String other = IP_LANGS[gIpLang].name;
  return dir == 0 ? String("외국어 → 한국어") : String("한국어 → ") + other;
}

// ---------------------------------------------------------------------
// 듣는 일꾼: 0.02초씩 듣고, 두 마이크를 하나로 합쳐 담는다
// ---------------------------------------------------------------------
static void ipMicTask(void *) {
  static int16_t in[640];
  digital_write(eAmp_Gain, 1);                             // 공식 녹음 함수도 듣는 동안 이렇게 한다
  while (gIpRun) {
    size_t got = 0;
    xSemaphoreTake(xI2SMutex, portMAX_DELAY);
    i2s_read(I2S_NUM_0, in, sizeof(in), &got, pdMS_TO_TICKS(200));
    xSemaphoreGive(xI2SMutex);
    uint32_t n = got / 4, head = gIpHead;
    if (n == 0) { vTaskDelay(pdMS_TO_TICKS(10)); continue; }
    if (head - gIpTail + n > IP_RING) continue;            // 인터넷이 밀려 가득 찼다: 이 조각은 버린다
    for (uint32_t i = 0; i < n; i++) gIpRing[(head + i) % IP_RING] = (int16_t)(((int)in[i * 2] + in[i * 2 + 1]) / 2);
    __sync_synchronize();
    gIpHead = head + n;
  }
  digital_write(eAmp_Gain, 0);
  gIpMic = false;
  vTaskDelete(NULL);
}

// ---------------------------------------------------------------------
// 보내는 일꾼: 0.25초(밀리면 1초까지)씩 보내고, 자막이 바뀌었으면 그림을 받는다. 보안 연결은 이어서 쓴다
// ---------------------------------------------------------------------
static void ipFail(const String &why) {
  strncpy(gIpWhy, why.c_str(), sizeof(gIpWhy) - 1);
  gIpWhy[sizeof(gIpWhy) - 1] = 0;
  __sync_synchronize();
  gIpFailed = true;
}

// 보낼 소리를 조금씩 꺼내 주는 통. K10 의 보안 연결은 한 번에 16384바이트까지만 보내고, 더 큰 것을 통째로 주면
// 나머지를 버리고 "실패"로 끝낸다(연결하는 동안 밀린 소리 1초 = 32000바이트 → 늘 "서버와 연결이 끊겼어요").
// 통으로 주면 K10 이 1460바이트씩 나눠 끝까지 보낸다.
class IpSound : public Stream {
 public:
  IpSound(const uint8_t *data, size_t size) : at(data), left(size) {}
  int available() override { return (int)left; }
  int peek() override { return left ? *at : -1; }
  int read() override { if (!left) return -1; left--; return *at++; }
  size_t readBytes(char *out, size_t n) override {
    if (n > left) n = left;
    memcpy(out, at, n);
    at += n;
    left -= n;
    return n;
  }
  size_t write(uint8_t) override { return 0; }
 private:
  const uint8_t *at;
  size_t left;
};

static bool ipTakePicture(HTTPClient &http, uint8_t *to) {
  WiFiClient *in = http.getStreamPtr();
  int got = 0;
  unsigned long last = millis();
  while (got < IP_BYTES && millis() - last < 4000) {
    size_t n = in->available();
    if (!n) { delay(5); continue; }
    got += in->readBytes(to + got, min(n, (size_t)(IP_BYTES - got)));
    last = millis();
  }
  return got == IP_BYTES;
}

static void ipTalk() {
  static const char *KEEP[] = { "X-Ver", "X-Ready" };
  WiFiClientSecure safe;
  HTTPClient http;
  http.setReuse(true);
  http.collectHeaders(KEEP, 2);
  uint32_t turn = gIpTurn;
  bool fresh = true;
  int miss = 0;
  String ver = "0";
  while (gIpRun && !gIpFailed) {
    if (turn != gIpTurn) { turn = gIpTurn; fresh = true; ver = "0"; gIpTail = gIpHead; }
    uint32_t tail = gIpTail, n = gIpHead - tail;
    if (n < IP_RATE / 4 || gIpNew) { delay(15); continue; }
    __sync_synchronize();
    if (n > IP_RATE) n = IP_RATE;
    for (uint32_t i = 0; i < n; i++) gIpSend[i] = gIpRing[(tail + i) % IP_RING];
    gIpTail = tail + n;
    String to = gIpDir == 0 ? "ko" : IP_LANGS[gIpLang].code;
    homeBegin(http, safe, "/live?to=" + to + "&have=" + ver + (fresh ? "&new=1" : ""), 8000);
    http.addHeader("Content-Type", "application/octet-stream");
    IpSound sound((const uint8_t *)gIpSend, n * 2);
    int code = http.sendRequest("POST", &sound, n * 2);
    if (code != 200) Serial.printf("[interp] send %u -> %d, heap %uk (big %uk)\n", (unsigned)(n * 2), code,
                                   (unsigned)(ESP.getFreeHeap() / 1024), (unsigned)(ESP.getMaxAllocHeap() / 1024));
    if (code == 200) {
      miss = 0;
      bool same = turn == gIpTurn;                         // 그사이 방향을 바꿨으면 예전 자막은 버린다
      if (same) { fresh = false; gIpReady = http.header("X-Ready") == "1"; }
      if (http.getSize() == IP_BYTES) {
        if (!ipTakePicture(http, gIpGot)) { http.end(); safe.stop(); continue; }
        if (same) { ver = http.header("X-Ver"); gIpGotTurn = turn; __sync_synchronize(); gIpNew = true; }
      }
    } else if (code > 0 && code != 502 && code != 504) {
      JsonDocument doc;
      String body = http.getString();
      String why = deserializeJson(doc, body.c_str(), body.length()) ? "" : (const char *)(doc["error"] | "");
      ipFail(why.length() ? why : String(code));
    } else {                                               // 잠깐 끊긴 것은 다섯 번까지 봐준다
      if (++miss >= 5) ipFail("lost" + String(code));      // 번호도 같이 보여 준다
      safe.stop();
      delay(300 * miss);
    }
    http.end();
  }
  http.setReuse(false);
  http.end();
  safe.stop();
}

static void ipNetTask(void *) {
  ipTalk();                // 일꾼을 끝내기 전에 연결과 글자들을 모두 치우려고 함수를 따로 뒀다
  gIpNet = false;
  vTaskDelete(NULL);
}

// ---------------------------------------------------------------------
// 켜고 끄기
// ---------------------------------------------------------------------
static bool interpBusy() { return gIpRun; }
static bool interpClosing() { return gIpNet && !gIpRun; }

static void interpStop(const String &msg) {
  bool was = gIpRun;
  gIpRun = false;
  gIpMsg = msg;
  if (!was) return;
  unsigned long t0 = millis();
  while (gIpMic && millis() - t0 < 400) delay(10);         // 마이크를 놓을 때까지만 기다린다. 보내던 것은 뒤에서 마저 끝난다
  led(0x000000);
  Serial.printf("[interp] stop\n");
}

static void ipClear() { gIpHas = false; gIpReady = false; gIpShownReady = false; gIpHeardAt = millis(); }

static String ipReason() {
  String w = gIpWhy;
  if (w == "no_key") return "서버에 구글 열쇠를 넣어 주세요";
  if (w == "key") return "구글 열쇠가 맞지 않아요";
  if (w == "quota") return "오늘 무료로 쓸 양을 다 썼어요";
  if (w == "no_free") return "이 구글 열쇠는 무료로 쓸 수 없어요";
  if (w == "place") return "서버가 있는 나라에서는 구글 통역이 안 돼요";
  if (w == "wrong_token") return "암호(PET_TOKEN)가 달라요";
  if (w == "404" || w == "lost-1") {   // lost-1 = 서버에 아예 못 닿음   // 우리 서버가 아니라 문지기(Traefik)가 "그런 집 없음"이라고 한 것: 주소를 잘못 적었다
    String host = petHomeUrl();
    host.replace("https://", "");
    return String(w == "404" ? "서버 주소가 틀려요. secrets.h 확인: " : "서버를 못 찾았어요. 찾아간 곳: ") + host;
  }
  if (w == "origin" || w == "403") return "재간이 집을 새 버전으로 올려 주세요";
  if (w.startsWith("lost")) return String("서버와 연결이 끊겼어요 (") + w.substring(4) + ")";
  return "통역 서버가 대답하지 않아요";
}

static void interpDraw();
static void ipShowNow() { clearScreen(); interpDraw(); showCanvas(); }

static void interpStart() {
  gIpMsg = "";
  if (!fbOn()) { gIpMsg = "config.h 의 FAST_DRAW 를 1 로 해 주세요"; return; }
  if (recBusy()) { gIpMsg = "녹음부터 멈춰 주세요"; return; }
  if (!homeSet()) { gIpMsg = "secrets.h 에 서버 주소가 없어요"; return; }
  if (!gWifiOk) {
    gIpMsg = "와이파이를 찾고 있어요";
    ipShowNow();
    bool ok = wifiConnect();
    gIpMsg = ok ? "" : "와이파이가 없어요";
    if (!ok) return;
  }
  netWaitAsk();
  unsigned long t0 = millis();
  while ((gIpNet || gIpMic) && millis() - t0 < 3000) delay(20);   // 방금 끈 것이 마저 끝나기를 기다린다
  if (gIpNet || gIpMic) { gIpMsg = "잠시 뒤에 다시 눌러 주세요"; return; }
  if (!gIpRing) gIpRing = (int16_t *)heap_caps_malloc(IP_RING * 2, MALLOC_CAP_SPIRAM);
  if (!gIpSend) gIpSend = (int16_t *)heap_caps_malloc(IP_RATE * 2, MALLOC_CAP_SPIRAM);
  if (!gIpGot) gIpGot = (uint8_t *)heap_caps_malloc(IP_BYTES, MALLOC_CAP_SPIRAM);
  if (!gIpShow) gIpShow = (uint8_t *)heap_caps_malloc(IP_BYTES, MALLOC_CAP_SPIRAM);
  if (!gIpRing || !gIpSend || !gIpGot || !gIpShow) { gIpMsg = "기억 공간이 모자라요. 껐다 켜 주세요"; return; }
  gIpHead = gIpTail = 0;
  gIpNew = gIpFailed = false;
  ipClear();
  gIpRun = gIpMic = gIpNet = true;
  if (xTaskCreatePinnedToCore(ipMicTask, "ipmic", 4 * 1024, nullptr, 4, nullptr, 1) != pdPASS) gIpMic = false;
  if (!gIpMic || xTaskCreatePinnedToCore(ipNetTask, "ipnet", 12 * 1024, nullptr, 1, nullptr, 0) != pdPASS) {
    gIpNet = false;
    interpStop("기억 공간이 모자라요. 껐다 켜 주세요");
    return;
  }
  led(C_BLUE);             // 파란 불 = 듣고 있다
  Serial.printf("[interp] start, heap %uk\n", (unsigned)(ESP.getFreeHeap() / 1024));
}

static void ipChange() { if (gIpRun) { ipClear(); gIpTurn = gIpTurn + 1; } }

// 고른 말을 판 안의 저장 칸에 적어 둔다 (차례가 바뀌어도 맞게 이름표로)
static void ipLoadLang() {
  static bool loaded = false;
  if (loaded) return;
  loaded = true;
  Preferences box;
  if (!box.begin("interp", true)) return;                   // 아직 고른 적이 없다
  String code = box.getString("lang", "");
  box.end();
  for (int i = 0; i < IP_LANG_N; i++) if (code == IP_LANGS[i].code) gIpLang = i;
}
static void ipSaveLang() {
  Preferences box;
  if (!box.begin("interp", false)) return;
  box.putString("lang", IP_LANGS[gIpLang].code);
  box.end();
}

static void interpActionA() {
  if (gIpPick >= 0) { gIpPick = (gIpPick + 1) % IP_LANG_N; return; }
  if (!gIpRun) { interpStart(); return; }
  gIpDir = 1 - gIpDir;
  ipChange();
}

static void interpHoldA() {
  if (gIpPick < 0) { gIpPick = gIpLang; return; }           // 목록 열기
  bool other = gIpPick != gIpLang;
  gIpLang = gIpPick;
  gIpPick = -1;
  if (!other) return;
  ipSaveLang();
  if (gIpDir == 1) ipChange();
}

static bool interpWantsB() { return gIpPick >= 0; }
static void interpActionB() { gIpPick = -1; }

static void interpLeave() { gIpPick = -1; interpStop(""); }
static void interpEnter() { ipLoadLang(); }

// ---------------------------------------------------------------------
// 화면
// ---------------------------------------------------------------------
static void ipDrawPicture(const uint8_t *pic, int y0, int rows, int from, uint32_t color) {
#if FB_USED
  lv_color_t c = lv_color_hex(dim(color));
  for (int y = 0; y < rows; y++)
    for (int x = 0; x < IP_W; x++) {
      int v = pic[((from + y) * IP_W + x) >> 2] >> (6 - (x & 3) * 2) & 3;
      if (v) fbBlend(x, y0 + y, c, v / 3.0f);
    }
  fbTouch(y0, y0 + rows);
#endif
}

static void ipDrawPick() {
  static const int ROWS = 7, STEP = 32;
  textCenterAt("한국어를 어느 말로?", 144, 6, C_YEL, 16);
  int page = gIpPick / ROWS;
  for (int i = 0; i < ROWS && page * ROWS + i < IP_LANG_N; i++) {
    int k = page * ROWS + i, y = 34 + i * STEP;
    if (k == gIpPick) roundRect(12, y, SCR_W - 24, STEP - 4, 8, C_YEL);
    text(IP_LANGS[k].name, 28, y + 6, k == gIpPick ? 0x000000 : C_WHITE, 16);
    if (k == gIpLang) text("지금", SCR_W - 60, y + 6, k == gIpPick ? 0x000000 : C_GREY, 16);
  }
  int pages = (IP_LANG_N + ROWS - 1) / ROWS;
  textCenter(String(page + 1) + "/" + String(pages) + "  A: 아래 · 길게: 고르기", 262, C_GREY, 16);
  textCenter("B: 닫기", 282, C_GREY, 16);
}

static void interpDraw() {
  drawTag("통역");
  if (gIpPick >= 0) { ipDrawPick(); return; }
  if (!gIpRun) {
    textCenter(ipDirName(gIpDir), 40, C_YEL, 16);
    if (gIpMsg.length()) {
      String rows[3];
      int n = lyrWrap(gIpMsg, rows, 3);
      for (int i = 0; i < n; i++) textCenter(rows[i], 100 + i * 24, C_AMBER, 16);
    } else {
      textCenter("A를 누르고", 90, C_WHITE, 24);
      textCenter("말해 보세요", 125, C_WHITE, 24);
      textCenter("듣는 동안 소리가 구글로 가요", 176, C_GREY, 16);
    }
    textCenter("A: 시작", 232, C_GREY, 16);
    textCenter(String("A 길게: 상대 말 (") + IP_LANGS[gIpLang].name + ")", 256, C_GREY, 16);
    return;
  }
  textCenterAt(ipDirName(gIpDir), 144, 6, C_YEL, 16);
  if (gIpHas) {
    ipDrawPicture(gIpShow, 34, IP_TOP, 0, C_WHITE);
    fillRect(8, 138, SCR_W - 16, 1, 0x3A3F48);
    ipDrawPicture(gIpShow, 144, IP_BOTTOM, IP_TOP, C_YEL);
  } else {
    textCenter(gIpReady ? "듣고 있어요" : "연결하고 있어요", 130, C_WHITE, 16);
  }
  textCenter(String("A: ") + ipDirName(1 - gIpDir) + " · B: 끝", 276, C_GREY, 16);   // A 를 누르면 바뀔 방향
}

static bool interpTick() {
  if (!gIpRun) return false;
  if (gIpFailed) { interpStop(ipReason()); return true; }
  bool changed = false;
  if (gIpNew && gIpGotTurn != gIpTurn) gIpNew = false;      // 방향을 바꾸기 전의 자막
  if (gIpNew) {
    __sync_synchronize();
    uint8_t *t = gIpShow; gIpShow = gIpGot; gIpGot = t;
    gIpHas = false;
    for (int i = 0; i < IP_BYTES && !gIpHas; i++) gIpHas = gIpShow[i] != 0;
    gIpHeardAt = millis();
    __sync_synchronize();
    gIpNew = false;
    changed = true;
  }
  if (gIpReady != gIpShownReady) { gIpShownReady = gIpReady; changed = changed || !gIpHas; }
  if (INTERP_IDLE_SEC > 0 && millis() - gIpHeardAt >= (unsigned long)INTERP_IDLE_SEC * 1000UL) {
    interpStop("한동안 말이 없어서 쉬고 있어요");
    return true;
  }
  return changed;
}
