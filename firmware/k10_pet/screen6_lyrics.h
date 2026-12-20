// 화면 6 · 가사 큐브 (만드는 순서 7번 + 2026-12-20 음악 기능)
// 노래가 없을 때: config.h 의 단어를 한 번에 하나씩 크게 띄운다 (예전 가사 큐브). A = 멈춤 / 다시 재생
// 노래가 있을 때: 서버(zegan-alerts)가 알려 준 "지금 노래"의 가사를 띄운다. 화면은 세 가지다.
//   (가) 박자 가사가 있으면   노래에 맞춰 한 줄씩 저절로.            A = 멈춤 / 다시 따라가기
//   (나) 글 가사만 있으면     가사 전체를 넘겨 본다.                 A = 아래 · B = 위 · B 1초 = 나가기
//   (다) 가사가 없으면        곡 이름과 가수만
// A 3초: 주변에 나오는 노래를 RECOGNIZE_SECONDS 초 듣고(파란 불) 서버로 보내(보라 불) 곡을 알아낸다(초록 불).
//        녹음은 카드를 거치므로 메모리 카드가 있어야 한다. 알아낸 곡은 (나) 넘겨 보기로 보여 준다.
// 서버 창구 (zegan-alerts 에 같이 만든다. 없으면 404 → 예전 가사 큐브로 돈다):
//   GET  /api/pet/music?have=<곡 id>   → { id, title, artist, kind: sync|plain|none, posMs, playing, lines: [{ t, s }] }
//   POST /api/pet/recognize (녹음 파일) → { found, id, title, artist, kind, lines }
// 실물에서는 아직 돌려 보지 않았다.
#pragma once

static const char *LYRICS[] = LYRIC_WORDS;
static const int LYRIC_N = sizeof(LYRICS) / sizeof(LYRICS[0]);
static int gLyricI = 0;
static bool gLyricPlay = true;
static unsigned long gLyricAt = 0;

// ---------------------------------------------------------------------
// 가사 보관
// ---------------------------------------------------------------------
enum LyrKind { LYK_DEMO = 0, LYK_SYNC, LYK_PLAIN, LYK_TITLE };
struct LyrRow { long ms = -1; String s; };       // 박자 가사: ms = 그 줄이 나오는 때. 넘겨 보기: 화면 한 줄
static const int LYR_MAX = 240;
static const int LYR_W = 224;                     // 글자가 들어가는 폭 (점)
static const int LYR_PAGE_ROWS = 10;              // 넘겨 보기 한 쪽의 줄 수
static LyrRow gLyr[LYR_MAX];
static int gLyrN = 0;
static LyrKind gLyrKind = LYK_DEMO;
static String gLyrTitle = "", gLyrArtist = "";
static String gLyrPhoneId = "";                   // 폰에서 트는 곡 (서버가 붙인 id)
static bool gLyrHeard = false;                    // 지금 보이는 곡이 "들어서 알아낸 곡"인가
static bool gLyrPlaying = false;
static long gLyrPosMs = 0;                        // gLyrPosAt 때 노래의 위치
static unsigned long gLyrPosAt = 0;
static bool gLyrFollow = true;                    // 박자 따라가는 중 (A 로 멈춤)
static int gLyrPage = 0;
static int gLyrShownIdx = -2;                     // 마지막으로 그린 줄 번호
static unsigned long gLyrPollAt = 0, gLyrPollGap = 0;

// 듣고 알아내기
enum LyrRec { LR_IDLE = 0, LR_LISTEN, LR_THINK, LR_FOUND, LR_MSG };
static LyrRec gLyrRec = LR_IDLE;
static String gLyrMsg = "";
static unsigned long gLyrRecUntil = 0;
static const char *SONG_IN_K10 = "S:/song_in.wav";
static const char *SONG_IN_SD  = "/song_in.wav";

// 글자 하나가 몇 바이트인가 (UTF-8)
static int lyrCharLen(unsigned char c) { return c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : 4; }

// 긴 줄을 화면 폭에 맞게 나눈다. 되도록 띄어쓰기에서 끊는다. 돌려주는 값 = 나눈 줄 수
static int lyrWrap(const String &src, String out[], int maxOut) {
  int n = 0;
  String cur = "";
  const char *p = src.c_str();
  int len = src.length(), i = 0;
  while (i < len && n < maxOut) {
    int cl = lyrCharLen((unsigned char)p[i]);
    if (i + cl > len) cl = len - i;
    String ch = src.substring(i, i + cl);
    if (cur.length() && textWidth(cur + ch, 16) > LYR_W) {
      int sp = -1;
      for (int k = cur.length() - 1; k > 0; k--) if (cur[k] == ' ') { sp = k; break; }
      if (sp > 0 && ch != " ") {
        out[n++] = cur.substring(0, sp);
        cur = cur.substring(sp + 1);
      } else {
        out[n++] = cur;
        cur = "";
        if (ch == " ") { i += cl; continue; }
      }
      if (n >= maxOut) { cur = ""; break; }
    }
    cur += ch;
    i += cl;
  }
  if (cur.length() && n < maxOut) out[n++] = cur;
  if (n == 0 && maxOut > 0) out[n++] = "";
  return n;
}

static void lyricsClear() {
  for (int i = 0; i < gLyrN; i++) gLyr[i].s = "";
  gLyrN = 0;
  gLyrKind = LYK_DEMO;
  gLyrTitle = ""; gLyrArtist = "";
  gLyrHeard = false;
  gLyrPage = 0;
  gLyrFollow = true;
  gLyrShownIdx = -2;
}

// 새 곡을 담기 시작한다. heard = 들어서 알아낸 곡 (박자를 몰라 넘겨 보기로 담는다)
static void lyricsBegin(const String &title, const String &artist, LyrKind kind, bool heard) {
  lyricsClear();
  gLyrTitle = title; gLyrArtist = artist;
  gLyrHeard = heard;
  gLyrKind = (heard && kind == LYK_SYNC) ? LYK_PLAIN : kind;
}

static void lyricsAddLine(long ms, const String &s) {
  if (gLyrKind == LYK_SYNC) {
    if (gLyrN < LYR_MAX) { gLyr[gLyrN].ms = ms; gLyr[gLyrN].s = s; gLyrN++; }
    return;
  }
  if (gLyrKind != LYK_PLAIN) return;
  String rows[4];
  int n = lyrWrap(s, rows, 4);
  for (int i = 0; i < n && gLyrN < LYR_MAX; i++) { gLyr[gLyrN].ms = -1; gLyr[gLyrN].s = rows[i]; gLyrN++; }
}

static void lyricsEnd(long posMs, bool playing) {
  if ((gLyrKind == LYK_SYNC || gLyrKind == LYK_PLAIN) && gLyrN == 0) gLyrKind = LYK_TITLE;
  gLyrPosMs = posMs;
  gLyrPosAt = millis();
  gLyrPlaying = playing;
}

static long lyricsPos() {
  long p = gLyrPosMs + LYRIC_OFFSET_MS;
  if (gLyrPlaying) p += (long)(millis() - gLyrPosAt);
  return p;
}

// 지금 나올 줄 번호 (−1 = 아직 첫 줄 전)
static int lyricsIdx() {
  long p = lyricsPos();
  int idx = -1;
  for (int i = 0; i < gLyrN; i++) { if (gLyr[i].ms <= p) idx = i; else break; }
  return idx;
}

static int lyricsPages() { return gLyrN <= 0 ? 1 : (gLyrN + LYR_PAGE_ROWS - 1) / LYR_PAGE_ROWS; }

// 넘겨 보기 중인가 (이때는 B 짧게 = 위로)
static bool lyricsWantsB() { return gLyrRec == LR_IDLE && gLyrKind == LYK_PLAIN; }
// 듣는 중·찾는 중인가 (이때는 화면을 옮기지 않는다)
static bool lyricsBusy() { return gLyrRec == LR_LISTEN || gLyrRec == LR_THINK; }

// ---------------------------------------------------------------------
// 그리기
// ---------------------------------------------------------------------
static void lyrBold(const String &s, int y, uint32_t c) { textCenter(s, y, c, 16); int x = (SCR_W - textWidth(s, 16)) / 2; text(s, (x < 0 ? 0 : x) + 1, y, c, 16); }

static String lyrFirstRow(const String &s) { String r[1]; lyrWrap(s, r, 1); return r[0]; }

static void lyricsDrawSong() {
  String foot = gLyrArtist.length() ? gLyrArtist + " · " + gLyrTitle : gLyrTitle;
  if (gLyrKind == LYK_TITLE) {
    drawTag(T("가사", "LYRICS"));
    String rows[2];
    int n = lyrWrap(gLyrTitle, rows, 2);
    for (int i = 0; i < n; i++) lyrBold(rows[i], 112 + i * 24, C_WHITE);
    textCenter(lyrFirstRow(gLyrArtist), 112 + n * 24 + 8, C_GREY, 16);
    textCenter(T("가사를 찾지 못했어요", "NO LYRICS FOUND"), 268, C_GREY, 16);
    return;
  }
  if (gLyrKind == LYK_SYNC) {
    drawTag(T("가사 · 박자", "LYRICS · SYNC"));
    text(gLyrFollow ? (gLyrPlaying ? T("따라가는 중", "FOLLOW") : T("폰 멈춤", "PAUSED")) : T("A 멈춤", "A HOLD"), 150, 6, C_GREY, 16);
    int idx = gLyrFollow ? lyricsIdx() : gLyrShownIdx;
    if (idx < -1) idx = lyricsIdx();
    gLyrShownIdx = idx;
    String cur[3];
    int n = idx >= 0 ? lyrWrap(gLyr[idx].s, cur, 3) : 0;
    int y = 138 - n * 12;
    if (idx > 0) textCenter(lyrFirstRow(gLyr[idx - 1].s), y - 30, C_GREY, 16);
    if (idx < 0) textCenter("...", 130, C_GREY, 16);
    for (int i = 0; i < n; i++) lyrBold(cur[i], y + i * 24, C_AMBER);
    if (idx + 1 < gLyrN) textCenter(lyrFirstRow(gLyr[idx + 1].s), y + n * 24 + 8, C_GREY, 16);
    textCenter(lyrFirstRow(foot), 268, C_GREY, 16);
    return;
  }
  // 넘겨 보기
  drawTag(T("가사 · 넘겨 보기", "LYRICS · READ"));
  int pages = lyricsPages();
  if (gLyrPage >= pages) gLyrPage = pages - 1;
  int from = gLyrPage * LYR_PAGE_ROWS;
  for (int i = 0; i < LYR_PAGE_ROWS && from + i < gLyrN; i++) textCenter(gLyr[from + i].s, 34 + i * 22, C_WHITE, 16);
  textCenter(String(T("A 아래 · B 위 · ", "A DOWN · B UP · ")) + String(gLyrPage + 1) + "/" + String(pages), 268, C_GREY, 16);
}

static void lyricsDraw() {
  switch (gLyrRec) {
    case LR_LISTEN:
      drawTag(T("가사 · 듣는 중", "LYRICS · LISTEN"));
      for (int i = 0; i < 5; i++) fillRect(70 + i * 22, 100 + (i % 2) * 15, 12, 50 - (i % 2) * 30, C_BLUE);
      textCenter(String(T("듣고 있어요 ", "LISTENING ")) + String(RECOGNIZE_SECONDS) + T("초", "s"), 180, C_WHITE, 16);
      return;
    case LR_THINK:
      drawTag(T("가사 · 찾는 중", "LYRICS · SEARCH"));
      lyrBold(T("무슨 노래지...", "WHAT SONG IS IT..."), 130, C_PURPLE);
      return;
    case LR_FOUND: {
      drawTag(T("가사 · 찾았어요", "LYRICS · FOUND"));
      String rows[2];
      int n = lyrWrap(gLyrTitle, rows, 2);
      for (int i = 0; i < n; i++) lyrBold(rows[i], 112 + i * 24, C_AMBER);
      textCenter(lyrFirstRow(gLyrArtist), 112 + n * 24 + 8, C_GREY, 16);
      return;
    }
    case LR_MSG:
      drawTag(T("가사", "LYRICS"));
      lyrBold(gLyrMsg, 130, C_AMBER);
      textCenter(T("A: 닫기 · A 3초: 다시 듣기", "A: CLOSE · HOLD A: RETRY"), 268, C_GREY, 16);
      return;
    default:
      break;
  }
  if (gLyrKind != LYK_DEMO) { lyricsDrawSong(); return; }
  // 노래가 없을 때: 예전 가사 큐브
  drawTag(T("가사 큐브", "LYRIC CUBE"));
  String w = LYRICS[gLyricI % LYRIC_N];
  textCenter(w, 140, C_WHITE, 24);
  textCenter(w, 141, C_WHITE, 24);
  textCenter(gLyricPlay ? T("노래를 기다려요 · A 3초: 듣기", "PLAYING · HOLD A: LISTEN") : T("멈춤", "PAUSED"), 268, C_GREY, 16);
}

static void lyricsShow(LyrRec r, uint32_t ledColor) {
  gLyrRec = r;
  led(ledColor);
  clearScreen(); lyricsDraw(); k10.canvas->updateCanvas();
}

static void lyricsSay(const String &msg) { gLyrMsg = msg; lyricsShow(LR_MSG, 0x000000); }

// ---------------------------------------------------------------------
// 서버에서 받기
// ---------------------------------------------------------------------
static LyrKind lyrKindFrom(const String &k) { return k == "sync" ? LYK_SYNC : k == "plain" ? LYK_PLAIN : LYK_TITLE; }

// 서버가 준 곡 하나를 담는다
static void lyricsLoadJson(JsonDocument &doc, bool heard) {
  lyricsBegin(String((const char *)(doc["title"] | "")), String((const char *)(doc["artist"] | "")), lyrKindFrom(String((const char *)(doc["kind"] | ""))), heard);
  for (JsonObject row : doc["lines"].as<JsonArray>()) {
    lyricsAddLine((long)(row["t"] | -1), String((const char *)(row["s"] | "")));
  }
  lyricsEnd((long)(doc["posMs"] | 0), (bool)(doc["playing"] | false));
}

// MUSIC_POLL_SEC 초마다 "지금 노래"를 묻는다. 화면이 바뀌어야 하면 true
static bool lyricsPoll(unsigned long now) {
#if MUSIC_SYNC
  if (gLyrPollAt != 0 && now - gLyrPollAt < gLyrPollGap) return false;
  if (netPaused()) return false;   // 녹음 중에는 묻지 않는다. 끝나면 바로 다시 묻는다
  gLyrPollAt = now ? now : 1;
  gLyrPollGap = (unsigned long)MUSIC_POLL_SEC * 1000UL;
  if (!gWifiOk) { gLyrPollGap = 30000; return false; }
  JsonDocument doc;
  int code = httpGetJson(String(ZEGAN_URL) + "/api/pet/music?have=" + urlEncode(gLyrPhoneId.c_str()), doc, 4000);
  gLyrPollAt = millis();
  if (code != 200) { gLyrPollGap = 30000; return false; }   // 서버에 창구가 없거나 끊김: 30초 뒤 다시
  String id = (const char *)(doc["id"] | "");
  if (id.length() == 0) {                                   // 폰에서 트는 노래가 없다
    bool had = gLyrPhoneId.length() > 0 && !gLyrHeard;
    gLyrPhoneId = "";
    if (had) lyricsClear();
    return had;
  }
  if (id != gLyrPhoneId) {                                  // 새 곡: 가사를 통째로 받는다 (들어서 알아낸 곡도 바꾼다)
    gLyrPhoneId = id;
    lyricsLoadJson(doc, false);
    Serial.printf("[music] %s / %s kind %d rows %d\n", gLyrTitle.c_str(), gLyrArtist.c_str(), (int)gLyrKind, gLyrN);
    return true;
  }
  if (!gLyrHeard) {                                         // 같은 곡: 위치와 재생 여부만 맞춘다
    bool was = gLyrPlaying;
    gLyrPosMs = (long)(doc["posMs"] | 0);
    gLyrPosAt = millis();
    gLyrPlaying = (bool)(doc["playing"] | false);
    return was != gLyrPlaying;
  }
#else
  (void)now;
#endif
  return false;
}

// A 3초 = 주변 노래를 듣고 알아낸다
static void lyricsActionHoldA() {
  if (lyricsBusy()) return;
  if (!gSdOk) { lyricsSay(T("메모리 카드가 필요해요", "NEED MEMORY CARD")); return; }
  if (recBusy()) { lyricsSay(T("녹음부터 멈춰 주세요", "STOP RECORDING FIRST")); return; }   // 마이크와 카드를 녹음기가 쓰는 중
  if (!gWifiOk && !wifiConnect()) { lyricsSay(T("와이파이가 없어요", "NO WIFI")); return; }

  // 1) 듣기
  lyricsShow(LR_LISTEN, C_BLUE);
  music.recordSaveToTFCard(SONG_IN_K10, RECOGNIZE_SECONDS);

  // 2) 서버에 보내기
  lyricsShow(LR_THINK, C_PURPLE);
  File in = SD.open(SONG_IN_SD, FILE_READ);
  if (!in) { lyricsSay(T("녹음이 안 됐어요", "NO RECORDING")); return; }
  WiFiClientSecure client;
  client.setInsecure();
  client.setHandshakeTimeout(15);   // 보안 연결은 15초까지만 기다린다 (기본 2분)
  HTTPClient http;
  http.begin(client, String(ZEGAN_URL) + "/api/pet/recognize");
  http.setTimeout(30000);
  http.addHeader("Content-Type", "audio/wav");
  if (strlen(ZEGAN_PASS) > 0) http.addHeader("x-live-pass", ZEGAN_PASS);
  int code = http.sendRequest("POST", &in, in.size());
  in.close();
  String body = code == 200 ? http.getString() : String("");
  http.end();
  if (code != 200) {
    lyricsSay(code == 401 ? T("암호가 틀려요", "WRONG PASSCODE") : code == 404 ? T("서버에 기능이 없어요", "SERVER HAS NO SUCH PAGE")
              : code == 503 ? T("서버에 열쇠가 없어요", "SERVER HAS NO KEY") : code < 0 ? T("서버를 못 찾았어요", "SERVER NOT FOUND") : T("서버 오류 ", "SERVER ") + String(code));
    return;
  }
  JsonDocument doc;
  if (deserializeJson(doc, body.c_str(), body.length())) { lyricsSay(T("대답이 이상해요", "BAD REPLY")); return; }
  if (!(bool)(doc["found"] | false)) { lyricsSay(T("못 알아들었어요", "COULD NOT TELL")); return; }

  // 3) 찾았다: 곡 이름을 3초 보여 주고 가사로
  lyricsLoadJson(doc, true);
  gLyrRecUntil = millis() + 3000;
  lyricsShow(LR_FOUND, C_GREEN);
}

// ---------------------------------------------------------------------
// 본 프로그램이 부르는 것
// ---------------------------------------------------------------------
static bool lyricsTick() {
  unsigned long now = millis();
  if (gLyrRec == LR_FOUND) {
    if (now >= gLyrRecUntil) { gLyrRec = LR_IDLE; led(0x000000); return true; }
    return false;
  }
  if (gLyrRec != LR_IDLE) return false;
  bool changed = lyricsPoll(now);
  if (gLyrKind == LYK_SYNC) {
    if (gLyrFollow && lyricsIdx() != gLyrShownIdx) changed = true;
    return changed;
  }
  if (gLyrKind != LYK_DEMO) return changed;
  if (gLyricPlay && now - gLyricAt >= LYRIC_MS) {
    gLyricAt = now;
    gLyricI = (gLyricI + 1) % LYRIC_N;
    changed = true;
  }
  return changed;
}

// A 짧게
static void lyricsActionA() {
  if (lyricsBusy() || gLyrRec == LR_FOUND) return;
  if (gLyrRec == LR_MSG) { gLyrRec = LR_IDLE; return; }
  if (gLyrKind == LYK_SYNC) { gLyrFollow = !gLyrFollow; return; }          // 멈춤 / 다시 따라가기
  if (gLyrKind == LYK_PLAIN) { if (gLyrPage < lyricsPages() - 1) gLyrPage++; return; }   // 아래로
  if (gLyrKind == LYK_DEMO) { gLyricPlay = !gLyricPlay; gLyricAt = millis(); }
}

// B 짧게 (넘겨 보기 중일 때만 본 프로그램이 넘겨 준다) = 위로
static void lyricsActionB() {
  if (gLyrPage > 0) gLyrPage--;
}

// 가사 화면에 들어올 때: 바로 한 번 묻는다
static void lyricsEnter() {
  gLyrPollAt = 0;
  gLyrShownIdx = -2;
  if (gLyrRec != LR_IDLE) gLyrRec = LR_IDLE;
}
