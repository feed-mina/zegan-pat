// 화면 6 · 유튜브 뮤직 (만드는 순서 7번 + 2026-12-20 음악 기능)
// 노래가 없을 때: 폰의 유튜브 뮤직과 이어지는 중인지, 무엇을 하면 되는지 보여 준다. A = 지금 다시 확인
//   (2026-12-23: 단어를 하나씩 띄우던 가사 큐브는 뺐다)
// 노래가 있을 때: 서버(zegan-alerts)가 알려 준 "지금 노래"의 가사를 띄운다. 화면은 세 가지다.
//   (가) 박자 가사가 있으면   노래에 맞춰 한 줄씩 저절로.            A = 멈춤 / 다시 따라가기
//   (나) 글 가사만 있으면     가사 전체를 넘겨 본다.                 A = 아래 · B = 위 · B 1초 = 나가기
//   (다) 가사가 없으면        곡 이름과 가수만
// A 3초: 주변에 나오는 노래를 RECOGNIZE_SECONDS 초 듣고(파란 불) 서버로 보내(보라 불) 곡을 알아낸다(초록 불).
//        녹음은 카드를 거치므로 메모리 카드가 있어야 한다. 알아낸 곡은 (나) 넘겨 보기로 보여 준다.
// 서버 창구 (zegan-alerts 에 같이 만든다. 없으면 404 → 서버를 새로 올리라는 안내):
//   GET  /api/pet/music?have=<곡 id>   → { id, title, artist, kind: sync|plain|none, posMs, playing, lines: [{ t, s }] }
//   POST /api/pet/recognize (녹음 파일) → { found, id, title, artist, kind, lines }
// 실물에서는 아직 돌려 보지 않았다.
#pragma once

static int gMusicCode = 0;          // 서버의 마지막 대답 번호. 0 = 아직 안 물어봄
static int gMusicShown = -9999;     // 화면에 그려 둔 상태 (바뀌면 다시 그린다)

// ---------------------------------------------------------------------
// 가사 보관
// ---------------------------------------------------------------------
enum LyrKind { LYK_IDLE = 0, LYK_SYNC, LYK_PLAIN, LYK_TITLE };
struct LyrRow { long ms = -1; String s; };       // 박자 가사: ms = 그 줄이 나오는 때. 넘겨 보기: 화면 한 줄
static const int LYR_MAX = 240;
static const int LYR_W = 224;                     // 글자가 들어가는 폭 (점)
static const int LYR_PAGE_ROWS = 10;              // 넘겨 보기 한 쪽의 줄 수
static LyrRow gLyr[LYR_MAX];
static int gLyrN = 0;
static LyrKind gLyrKind = LYK_IDLE;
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
static bool gMusicOpening = false;                // 노래를 틀어서 저절로 막 열렸다 (첫 대답 전)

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
  gLyrKind = LYK_IDLE;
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

// 넘겨 보기: A = 아래, B = 위. 끝에 닿으면 다음 화면으로 넘어간다 (마지막 쪽에서 A, 첫 쪽에서 B)
//   (2026-12-23: 전에는 끝에서 눌러도 그대로라 가사 화면에 갇혔다)
static bool lyricsReading() { return gLyrRec == LR_IDLE && gLyrKind == LYK_PLAIN; }
static bool lyricsWantsB() { return lyricsReading() && gLyrPage > 0; }
static bool lyricsAtEnd() { return lyricsReading() && gLyrPage >= lyricsPages() - 1; }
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
  String key = gLyrPage >= pages - 1 ? T("A 다음 화면 · ", "A NEXT · ") : T("A 아래 · ", "A DOWN · ");
  key += gLyrPage == 0 ? T("B 다음 화면 · ", "B NEXT · ") : T("B 위 · ", "B UP · ");
  if (pages == 1) key = T("B: 다음 화면 · ", "B: NEXT · ");
  textCenter(key + String(gLyrPage + 1) + "/" + String(pages), 268, C_GREY, 16);
}

// 노래가 없을 때: 유튜브 뮤직과 이어졌는지. −1 = 와이파이 없음 · 0 = 묻는 중 · 200 = 서버까지는 됨(폰에서 온 노래가 없음) · 나머지 = 오류
static int musicState() { return !gWifiOk ? -1 : gMusicCode < 0 ? -2 : gMusicCode; }

static void musicDrawIdle() {
  int s = gMusicShown = musicState();
  drawTag(T("유튜브 뮤직", "YOUTUBE MUSIC"));
  // 가운데 음표
  uint32_t c = s == 200 ? C_YEL : s == 0 ? C_BLUE : C_AMBER;
  fillCircle(106, 104, 11, c);
  fillCircle(140, 96, 11, c);
  line(115, 102, 115, 58, c, 5);
  line(149, 94, 149, 50, c, 5);
  line(115, 58, 149, 50, c, 9);
#if !MUSIC_SYNC
  textCenter(T("config.h 의 MUSIC_SYNC 를", "SET MUSIC_SYNC"), 146, C_WHITE, 16);
  textCenter(T("1 로 바꾸면 이어져요", "TO 1 IN config.h"), 170, C_WHITE, 16);
#else
  if (s == 200) {
    textCenter(T("노래를 기다려요", "WAITING"), 132, C_WHITE, 24);
    textCenter(T("폰에서 유튜브 뮤직을 틀면", "PLAY YOUTUBE MUSIC"), 170, C_WHITE, 16);
    textCenter(T("여기에 가사가 떠요", "ON YOUR PHONE"), 190, C_WHITE, 16);
    textCenter(T("안 뜨면 폰의 Zegan 앱에서", "NOT SHOWING? OPEN ZEGAN APP"), 220, C_GREY, 16);
    textCenter(T("유튜브 뮤직을 켜 주세요", "AND TURN MUSIC ON"), 240, C_GREY, 16);
  } else if (s == 0) {
    textCenter(T("연결하는 중...", "CONNECTING..."), 140, C_WHITE, 24);
  } else {
    textCenter(T("아직 안 이어졌어요", "NOT CONNECTED"), 132, C_AMBER, 24);
    textCenter(s == -1 ? String(T("와이파이가 없어요", "NO WIFI")) : s == -2 ? String(T("서버를 못 찾았어요", "SERVER NOT FOUND"))
               : s == 401 ? String(T("암호(ZEGAN_PASS)가 달라요", "WRONG ZEGAN_PASS")) : s == 404 ? String(T("서버를 새로 올려 주세요", "UPDATE THE SERVER"))
               : String(T("서버 오류 ", "SERVER ERROR ")) + String(s), 176, C_WHITE, 16);
  }
#endif
  textCenter(T("A: 다시 확인 · 3초: 주변 듣기", "A: CHECK · HOLD A: LISTEN"), 268, C_GREY, 16);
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
  if (gLyrKind != LYK_IDLE) { lyricsDrawSong(); return; }
  // 노래를 틀어서 막 열렸을 때: 가사를 받는 동안
  if (gMusicOpening) {
    drawTag(T("가사", "LYRICS"));
    textCenter(T("가사를 가져오는 중...", "LOADING LYRICS..."), 140, C_GREY, 16);
    return;
  }
  musicDrawIdle();
}

static void lyricsShow(LyrRec r, uint32_t ledColor) {
  gLyrRec = r;
  led(ledColor);
  clearScreen(); lyricsDraw(); showCanvas();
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

// ---------------------------------------------------------------------
// 뒤에서 묻기: "지금 무슨 노래가 어디쯤 나오나". 화면이 멈추지 않게 따로 도는 일꾼이 묻고, 대답은 gAns 에 남긴다.
// gAsk 가 1 인 동안에는 일꾼만, 그 밖에는 본 프로그램만 gAns 를 만진다.
// ---------------------------------------------------------------------
#ifndef MUSIC_AUTO
#define MUSIC_AUTO 1
#endif
#ifndef MUSIC_WATCH_SEC
#define MUSIC_WATCH_SEC 10
#endif
#ifndef MUSIC_HOME_SEC
#define MUSIC_HOME_SEC 60
#endif
struct MusicAns { int code = 0; char id[20] = ""; long posMs = 0; bool playing = false; unsigned long at = 0; };
static MusicAns gAns;
static char gAskHave[20] = "";          // 이미 아는 곡 (서버가 가사를 다시 안 보내게)

static void askWork() {
  JsonDocument doc;
  int code = httpGetJson(String(ZEGAN_URL) + "/api/pet/music?have=" + urlEncode(gAskHave), doc, 4000, true);
  gAns.code = code;
  gAns.at = millis();
  gAns.posMs = (long)(doc["posMs"] | 0);
  gAns.playing = (bool)(doc["playing"] | false);
  const char *id = doc["id"] | "";
  strncpy(gAns.id, id, sizeof(gAns.id) - 1);
  gAns.id[sizeof(gAns.id) - 1] = 0;
}
static void askTask(void *) {
  askWork();             // 일꾼을 끝내기 전에 연결과 글자들을 모두 치우려고 함수를 따로 뒀다
  gAsk = 2;
  vTaskDelete(NULL);
}
// 묻기 시작. 뒤에서 못 돌리면: mustAnswer 이면 여기서 바로 묻고(잠깐 멈춤), 아니면 그만둔다
static bool askStart(const String &have, bool mustAnswer) {
  if (gAsk != 0) return false;
  strncpy(gAskHave, have.c_str(), sizeof(gAskHave) - 1);
  gAskHave[sizeof(gAskHave) - 1] = 0;
  gAsk = 1;
  bool room = ESP.getFreeHeap() >= 70 * 1024;   // 보안 연결 40k + 일꾼 12k + 여유 (제안값)
  if (room && xTaskCreatePinnedToCore(askTask, "music", 12 * 1024, nullptr, 1, nullptr, 0) == pdPASS) return true;
  if (mustAnswer) { askWork(); gAsk = 2; return true; }
  gAsk = 0;
  return false;
}

// 새 곡: 가사를 통째로 받는다 (이때만 화면이 잠깐 멈춘다). 받았으면 true
static bool lyricsFetchSong() {
  JsonDocument doc;
  int code = httpGetJson(String(ZEGAN_URL) + "/api/pet/music?have=", doc, 5000);
  String id = (const char *)(doc["id"] | "");
  if (code != 200 || id.length() == 0) return false;
  gLyrPhoneId = id;
  lyricsLoadJson(doc, false);
  Serial.printf("[music] kind %d rows %d\n", (int)gLyrKind, gLyrN);
  return true;
}

// MUSIC_POLL_SEC 초마다 "지금 노래"를 묻는다. 화면이 바뀌어야 하면 true
static bool lyricsPoll(unsigned long now) {
#if MUSIC_SYNC
  if (gAsk == 1) return false;
  if (gAsk == 0) {
    if (gLyrPollAt != 0 && now - gLyrPollAt < gLyrPollGap) return false;
    if (netPaused()) return false;   // 녹음 중에는 묻지 않는다. 끝나면 바로 다시 묻는다
    gLyrPollAt = now ? now : 1;
    gLyrPollGap = (unsigned long)MUSIC_POLL_SEC * 1000UL;
    if (!gWifiOk) { gLyrPollGap = 30000; return false; }
    askStart(gLyrPhoneId, true);
    if (gAsk != 2) return false;
  }
  gAsk = 0;   // 대답을 읽는다
  gMusicCode = gAns.code ? gAns.code : -1;
  gLyrPollAt = now ? now : 1;
  gLyrPollGap = (unsigned long)MUSIC_POLL_SEC * 1000UL;
  if (gAns.code != 200) { gLyrPollGap = 30000; return false; }   // 서버에 창구가 없거나 끊김: 30초 뒤 다시
  if (!gAns.id[0]) {                                        // 폰에서 트는 노래가 없다
    bool had = gLyrPhoneId.length() > 0 && !gLyrHeard;
    gLyrPhoneId = "";
    if (!gLyrHeard) gLyrPlaying = false;
    if (had) lyricsClear();
    return had;
  }
  if (gLyrPhoneId != gAns.id) return lyricsFetchSong();     // 새 곡 (들어서 알아낸 곡도 바꾼다)
  if (!gLyrHeard) {                                         // 같은 곡: 위치와 재생 여부만 맞춘다
    bool was = gLyrPlaying;
    gLyrPosMs = gAns.posMs;
    gLyrPosAt = gAns.at;
    gLyrPlaying = gAns.playing;
    return was != gLyrPlaying;
  }
#else
  (void)now;
#endif
  return false;
}

// ---------------------------------------------------------------------
// 노래를 틀면 저절로 가사 화면으로 (MUSIC_AUTO)
// ---------------------------------------------------------------------
static bool gMusicAuto = false;          // 지금 가사 화면이 저절로 열린 것인가
static bool gMusicDismissed = false;     // 노래 중에 버튼으로 나갔다 → 노래가 한 번 멈출 때까지 다시 열지 않는다
static unsigned long gWatchAt = 0, gWatchGap = 0, gQuietAt = 0;

// 버튼으로 가사 화면을 떠날 때 본 프로그램이 부른다
static void musicLeftByButton() { if (gLyrPlaying) gMusicDismissed = true; gMusicAuto = false; }

// 매 바퀴. 돌려주는 값: 1 = 가사 화면을 열 때 · −1 = 표정 화면으로 돌아갈 때 · 0 = 그대로
static int musicWatch(bool onFace, bool onLyrics, bool free) {
#if MUSIC_SYNC && MUSIC_AUTO
  unsigned long now = millis();
  if (onLyrics) {
    if (!gMusicAuto) return 0;
    if (gLyrPlaying || gLyrRec != LR_IDLE || gLyrHeard) { gQuietAt = 0; return 0; }
    if (gQuietAt == 0) gQuietAt = now ? now : 1;
    return now - gQuietAt >= (unsigned long)MUSIC_HOME_SEC * 1000UL ? -1 : 0;
  }
  if (!onFace) { if (gAsk == 2) gAsk = 0; return 0; }
  if (gAsk == 2) {
    gWatchGap = (unsigned long)(gAns.code == 200 ? MUSIC_WATCH_SEC : 60) * 1000UL;
    bool playing = gAns.code == 200 && gAns.id[0] && gAns.playing;
    if (gAns.code == 200 && !playing) gMusicDismissed = false;
    if (playing && !gMusicDismissed && free) {   // 대답(gAsk 2)은 남겨 둔다. 가사 화면이 바로 이어서 쓴다
      gMusicAuto = true;
      gQuietAt = 0;
      return 1;
    }
    gAsk = 0;
    return 0;
  }
  if (gAsk == 0 && gWifiOk && !netPaused() && (gWatchAt == 0 || now - gWatchAt >= gWatchGap)) {
    gWatchAt = now ? now : 1;
    gWatchGap = (unsigned long)MUSIC_WATCH_SEC * 1000UL;
    askStart(String(gAns.id), false);
  }
#else
  (void)onFace; (void)onLyrics; (void)free;
#endif
  return 0;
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
  netWaitAsk();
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
  if (gMusicOpening && gAsk != 1) { gMusicOpening = false; changed = true; }
  if (gLyrKind == LYK_SYNC) {
    if (gLyrFollow && lyricsIdx() != gLyrShownIdx) changed = true;
    return changed;
  }
  if (gLyrKind == LYK_IDLE && musicState() != gMusicShown) changed = true;
  return changed;
}

// A 짧게
static void lyricsActionA() {
  if (lyricsBusy() || gLyrRec == LR_FOUND) return;
  if (gLyrRec == LR_MSG) { gLyrRec = LR_IDLE; return; }
  if (gLyrKind == LYK_SYNC) { gLyrFollow = !gLyrFollow; return; }          // 멈춤 / 다시 따라가기
  if (gLyrKind == LYK_PLAIN) { if (gLyrPage < lyricsPages() - 1) gLyrPage++; return; }   // 아래로
  if (gLyrKind == LYK_IDLE) { gMusicCode = 0; gLyrPollAt = 0; }            // 지금 바로 다시 묻는다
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
