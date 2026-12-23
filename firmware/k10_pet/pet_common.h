// 여러 화면이 같이 쓰는 도구: 색, 글자, 불빛, 소리, 화면 아래 점 6개
#pragma once

// 화면 크기 (세로로 든 방향)
static const int SCR_W = 240;
static const int SCR_H = 320;

// 화면 번호. 가이드의 "화면 6개" 순서와 같다.
// SCR_SOUND 는 USE_SOUND_SCREEN 1 일 때만 넘기기에 들어간다 (기본은 뺌: 소리는 알람만).
// SCR_CAMERA 는 B 넘기기 맨 끝 (카메라 사진 화면, 카드가 있을 때만). SCR_ALARM 은 알람이 울릴 때만 (B 넘기기에는 없음)
enum ScreenId { SCR_FACE = 0, SCR_CLOCK, SCR_ARRIVAL, SCR_RECORDER, SCR_TALK, SCR_INTERP, SCR_LYRICS, SCR_SOUND, SCR_CAMERA, SCR_ALARM, SCR_COUNT };

// 화면 밝기 단계 (시계 화면에서 A로 바꾼다). 0 = 어둡게, 1 = 보통, 2 = 밝게
static uint8_t gBright = 2;

// 색을 밝기 단계에 맞춰 어둡게 만든다. 화면 빛 세기를 바꾸는 공식 기능이 없어서 색으로 흉내 낸다.
static uint32_t dim(uint32_t c) {
  static const uint8_t pct[3] = { 45, 75, 100 };
  uint32_t r = ((c >> 16) & 0xFF) * pct[gBright] / 100;
  uint32_t g = ((c >> 8) & 0xFF) * pct[gBright] / 100;
  uint32_t b = (c & 0xFF) * pct[gBright] / 100;
  return (r << 16) | (g << 8) | b;
}

static const uint32_t C_BG    = 0x000000;
static const uint32_t C_WHITE = 0xFFFFFF;
static const uint32_t C_GREY  = 0x8A8F98;
static const uint32_t C_PINK  = 0xFF8FAB;
static const uint32_t C_AMBER = 0xFBBF24;
static const uint32_t C_ORANGE= 0xFB923C;
static const uint32_t C_RED   = 0xEF4444;
static const uint32_t C_BLUE  = 0x60A5FA;
static const uint32_t C_PURPLE= 0xA78BFA;
static const uint32_t C_GREEN = 0x34D399;

// 재간이 색 (가이드: 감성 펫형 얼굴 + 워크스테이션 허브 5색)
static const uint32_t C_CREAM  = 0xF5F3E8;   // 낮 바탕
static const uint32_t C_NIGHT  = 0x173F35;   // 밤 바탕 · 진한 글자 (딥그린)
static const uint32_t C_INK    = 0x2B2B2B;   // 눈
static const uint32_t C_BODY   = 0xFFE07A;   // 몸
static const uint32_t C_BELLY  = 0xFFD23F;   // 배
static const uint32_t C_CREST  = 0xF5C33B;   // 머리 깃털 · 날개
static const uint32_t C_CHEEK  = 0xF7A8A0;   // 볼
static const uint32_t C_BEAK   = 0xF2843A;   // 부리 · 발
static const uint32_t C_YEL    = 0xF3CA58;   // 병아리 노랑 (강조)
static const uint32_t C_SAGE   = 0xA9BC9C;
static const uint32_t C_LINE   = 0xE3DCC4;   // 크림 위 선·빈 막대
static const uint32_t C_MUTED  = 0x6B7F77;   // 크림 위 흐린 글자
static const uint32_t C_BUS    = 0x3DAA5C;   // 노선 배지

// ---------------------------------------------------------------------
// 글자 쓰기. size 는 16 또는 24.
// KOREAN_TEXT 1: 프로그램 안에 넣은 한글 점 글꼴(ko_font.h)로 그린다. 영어·숫자도 같은 글꼴.
// KOREAN_TEXT 0: K10 기본 글꼴 (영어·숫자만 보인다)
// 화면 글은 T("한국어", "ENGLISH") 로 적어 두면 설정에 맞는 쪽이 나온다.
// ---------------------------------------------------------------------
#if KOREAN_TEXT
#include "ko_font.h"
#define T(ko, en) (ko)
#else
#define T(ko, en) (en)
#endif

// ---------------------------------------------------------------------
// 밑그림: 화면과 똑같은 크기의 그림을 메모리(PSRAM)에 먼저 다 그리고, showCanvas() 때 한 번에 내보낸다 (2026-12-23).
//   왜: K10 그리기 함수는 점 하나를 찍을 때도 작은 원을 그려서 느리고(한글 한 줄 = 원 수백 개),
//       카메라 영상이 켜져 있으면 다른 일꾼(cameDisPlayTask)이 그리는 도중의 그림판까지 화면에 내보낸다.
//       그래서 재간이가 조각조각 나타났다.
//   기본 글꼴(KOREAN_TEXT 0)은 K10 함수로만 그릴 수 있어서 예전 방식으로 그린다.
// ---------------------------------------------------------------------
#ifndef FAST_DRAW
#define FAST_DRAW 1
#endif
#define FB_USED (FAST_DRAW && KOREAN_TEXT)
#if FB_USED
static lv_color_t *gFb = nullptr;
static int gFbTop = SCR_H, gFbBottom = 0;   // 아직 안 내보낸 줄 (위 ~ 아래)
static bool gFbHole = false;                // 카메라 화면: 가운데를 비워 두고 위·아래 띠만 내보낸다
static const int CAM_TOP_H = 30, CAM_BOTTOM_H = 76;

static bool fbOn() { return gFb != nullptr; }
static void fbBegin() {
  if (!gFb) gFb = (lv_color_t *)heap_caps_malloc(SCR_W * SCR_H * sizeof(lv_color_t), MALLOC_CAP_SPIRAM);
  if (!gFb) Serial.println("[draw] no memory for one-shot drawing, using slow drawing");   // 메모리가 모자라면 예전 방식으로 그린다
}
static void fbTouch(int y0, int y1) {
  if (y0 < gFbTop) gFbTop = y0 < 0 ? 0 : y0;
  if (y1 > gFbBottom) gFbBottom = y1 > SCR_H ? SCR_H : y1;
}
static void fbRect(int x, int y, int w, int h, uint32_t color) {
  int x1 = x + w, y1 = y + h;
  if (x < 0) x = 0;
  if (y < 0) y = 0;
  if (x1 > SCR_W) x1 = SCR_W;
  if (y1 > SCR_H) y1 = SCR_H;
  if (x >= x1 || y >= y1) return;
  lv_color_t c = lv_color_hex(color);
  for (int j = y; j < y1; j++) {
    lv_color_t *p = gFb + j * SCR_W + x;
    for (int i = x; i < x1; i++) *p++ = c;
  }
  fbTouch(y, y1);
}
// 점 하나. cover = 0(안 칠함) ~ 1(꽉 칠함). 가장자리를 섞어서 매끈하게 보이게 한다
static void fbBlend(int x, int y, lv_color_t c, float cover) {
  if (x < 0 || y < 0 || x >= SCR_W || y >= SCR_H || cover <= 0) return;
  lv_color_t *p = gFb + y * SCR_W + x;
  *p = cover >= 1 ? c : lv_color_mix(c, *p, (uint8_t)(cover * 255));
}
// 두 점을 잇는 굵은 선. 두 점이 같으면 원이 된다. r = 굵기의 절반 (원이면 반지름)
static void fbStroke(int x1, int y1, int x2, int y2, float r, uint32_t color) {
  lv_color_t c = lv_color_hex(color);
  int pad = (int)r + 1;
  int left = min(x1, x2) - pad, right = max(x1, x2) + pad, top = min(y1, y2) - pad, bottom = max(y1, y2) + pad;
  float dx = x2 - x1, dy = y2 - y1, len2 = dx * dx + dy * dy;
  float in2 = r > 0.5f ? (r - 0.5f) * (r - 0.5f) : 0, out2 = (r + 0.5f) * (r + 0.5f);
  for (int y = top; y <= bottom; y++) {
    for (int x = left; x <= right; x++) {
      float px = x - x1, py = y - y1;
      if (len2 > 0) {
        float t = (px * dx + py * dy) / len2;
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        px -= t * dx;
        py -= t * dy;
      }
      float d2 = px * px + py * py;
      if (d2 >= out2) continue;
      fbBlend(x, y, c, d2 <= in2 ? 1 : r + 0.5f - sqrtf(d2));
    }
  }
  fbTouch(top, bottom + 1);
}
#else
static bool fbOn() { return false; }
static void fbBegin() {}
#endif

// 그린 것을 화면에 내보낸다. 화면 파일들은 updateCanvas() 대신 이것을 부른다.
static void showCanvas() {
#if FB_USED
  if (fbOn()) {
    if (gFbHole) {
      k10.canvas->canvasDrawBitmap(0, 0, SCR_W, CAM_TOP_H, (const uint8_t *)gFb);
      k10.canvas->canvasDrawBitmap(0, SCR_H - CAM_BOTTOM_H, SCR_W, CAM_BOTTOM_H, (const uint8_t *)(gFb + (SCR_H - CAM_BOTTOM_H) * SCR_W));
    } else if (gFbBottom > gFbTop) {
      k10.canvas->canvasDrawBitmap(0, gFbTop, SCR_W, gFbBottom - gFbTop, (const uint8_t *)(gFb + gFbTop * SCR_W));
    }
    gFbTop = SCR_H;
    gFbBottom = 0;
  }
#endif
  k10.canvas->updateCanvas();
}

#if KOREAN_TEXT
// UTF-8 글자 하나를 읽고 다음 자리로 넘어간다
static uint16_t utf8Next(const char *&p) {
  unsigned char c = (unsigned char)*p++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && *p) return ((c & 0x1F) << 6) | ((unsigned char)*p++ & 0x3F);
  if ((c & 0xF0) == 0xE0 && p[0] && p[1]) {
    uint16_t v = ((c & 0x0F) << 12) | (((unsigned char)p[0] & 0x3F) << 6) | ((unsigned char)p[1] & 0x3F);
    p += 2;
    return v;
  }
  while ((*p & 0xC0) == 0x80) p++;   // 4바이트 글자(그림 문자 등)는 건너뛴다
  return '?';
}

static const KoGlyph *koFind(const KoFont &f, uint16_t cp) {
  int lo = 0, hi = f.n - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    if (f.glyphs[mid].cp == cp) return &f.glyphs[mid];
    if (f.glyphs[mid].cp < cp) lo = mid + 1; else hi = mid - 1;
  }
  return nullptr;
}

static int koWidth(const String &s, int size) {
  const KoFont &f = size >= 24 ? KO_FONT24 : KO_FONT16;
  int w = 0;
  for (const char *p = s.c_str(); *p; ) {
    uint16_t cp = utf8Next(p);
    const KoGlyph *g = koFind(f, cp);
    if (!g && size >= 24) g = koFind(KO_FONT16, cp);
    w += g ? g->w : size / 2;
  }
  return w;
}

// 점 글꼴로 그린다.
// K10 의 네모·선은 "선 굵기"만큼 테두리가 붙는다 (공식 기본값 10). 그 굵기가 남은 채로 글자의 한 줄을 네모로 그리면
// 글자가 뚱뚱해지고 옆 글자와 겹친다. 그래서 그리는 동안 굵기를 1로 두고, 점을 하나씩 찍는다 (KO_DRAW_MODE 1).
// KO_DRAW_MODE 0 은 이어진 점을 가는 네모 하나로 그리는 예전 방식 (빠르지만 판에 따라 굵게 나올 수 있다).
// KO_DRAW_MODE 2 는 이어진 점을 굵기 1 짜리 가로선 하나로 그린다 (1 보다 그리는 횟수가 3~4배 적다. 실물 확인 전 — 시험용).
//   한글이 화면에 한 글자씩 천천히 나타나면 config.h 에 #define KO_DRAW_MODE 2 로 바꿔 본다. 굵어지면 1 로 되돌린다.
#ifndef KO_DRAW_MODE
#define KO_DRAW_MODE 1
#endif
static uint8_t gLineW = 10;   // 지금 K10 에 걸려 있는 선 굵기 (line() 이 바꾼다)
static void koDraw(const String &s, int x, int y, uint32_t color, int size) {
  const KoFont &f = size >= 24 ? KO_FONT24 : KO_FONT16;
#if FB_USED
  if (fbOn()) {
    lv_color_t c = lv_color_hex(color);
    fbTouch(y, y + f.h);
    for (const char *p = s.c_str(); *p; ) {
      uint16_t cp = utf8Next(p);
      const KoFont *ff = &f;
      int yy = y;
      const KoGlyph *g = koFind(f, cp);
      if (!g && size >= 24) { ff = &KO_FONT16; yy = y + (f.h - 16) / 2; g = koFind(KO_FONT16, cp); }
      if (!g) {   // 글꼴에 없는 글자: 작은 네모 테두리
        int bw = size / 2 - 2, bh = ff->h - 6;
        fbRect(x + 1, y + 3, bw, 1, color); fbRect(x + 1, y + 2 + bh, bw, 1, color);
        fbRect(x + 1, y + 3, 1, bh, color); fbRect(x + bw, y + 3, 1, bh, color);
        x += size / 2;
        continue;
      }
      int bpr = (g->w + 7) / 8;
      const uint8_t *bits = ff->bits + g->off;
      for (int r = 0; r < ff->h; r++)
        for (int i = 0; i < g->w; i++)
          if (bits[r * bpr + (i >> 3)] & (0x80 >> (i & 7))) fbBlend(x + i, yy + r, c, 1);
      x += g->w;
    }
    return;
  }
#endif
  k10.canvas->canvasSetLineWidth(1);
  for (const char *p = s.c_str(); *p; ) {
    uint16_t cp = utf8Next(p);
    const KoFont *ff = &f;
    int yy = y;
    const KoGlyph *g = koFind(f, cp);
    if (!g && size >= 24) { ff = &KO_FONT16; yy = y + (f.h - 16) / 2; g = koFind(KO_FONT16, cp); }
    if (!g) {   // 글꼴에 없는 글자: 작은 네모
      k10.canvas->canvasRectangle(x + 1, y + 3, size / 2 - 2, ff->h - 6, color, color, false);
      x += size / 2;
      continue;
    }
    int bpr = (g->w + 7) / 8;
    const uint8_t *bits = ff->bits + g->off;
    for (int r = 0; r < ff->h; r++) {
      const uint8_t *row = bits + r * bpr;
      int run = -1;
      for (int c = 0; c <= g->w; c++) {
        bool on = c < g->w && (row[c >> 3] & (0x80 >> (c & 7)));
#if KO_DRAW_MODE == 1
        if (on) k10.canvas->canvasPoint(x + c, yy + r, color);
        continue;
#endif
        if (on && run < 0) run = c;
        if (!on && run >= 0) {
#if KO_DRAW_MODE == 2
          if (c - run == 1) k10.canvas->canvasPoint(x + run, yy + r, color);
          else k10.canvas->canvasLine(x + run, yy + r, x + c - 1, yy + r, color);
#else
          k10.canvas->canvasRectangle(x + run, yy + r, c - run, 1, color, color, true);
#endif
          run = -1;
        }
      }
    }
    x += g->w;
  }
  k10.canvas->canvasSetLineWidth(gLineW);   // 도형은 전과 똑같이 그려지게 굵기를 되돌린다
}
#endif

static void text(const String &s, int x, int y, uint32_t color, int size = 16) {
#if KOREAN_TEXT
  koDraw(s, x, y, dim(color), size);
#else
  k10.canvas->canvasText(s, x, y, dim(color),
                         size >= 24 ? k10.canvas->eCNAndENFont24 : k10.canvas->eCNAndENFont16,
                         50, false);
#endif
}

// 글자 폭 (점 수)
static int textWidth(const String &s, int size = 16) {
#if KOREAN_TEXT
  return koWidth(s, size);
#else
  return s.length() * (size / 2);   // 기본 글꼴은 대략 크기의 절반
#endif
}

// 가운데 맞춤 글자
static void textCenter(const String &s, int y, uint32_t color, int size = 16) {
  int x = (SCR_W - textWidth(s, size)) / 2;
  if (x < 0) x = 0;
  text(s, x, y, color, size);
}

// 가운데가 cx 인 글자
static void textCenterAt(const String &s, int cx, int y, uint32_t color, int size = 16) {
  text(s, cx - textWidth(s, size) / 2, y, color, size);
}

static void fillRect(int x, int y, int w, int h, uint32_t c) {
#if FB_USED
  if (fbOn()) { fbRect(x, y, w, h, dim(c)); return; }
#endif
  k10.canvas->canvasRectangle(x, y, w, h, dim(c), dim(c), true);
}

static void fillCircle(int x, int y, int r, uint32_t c) {
#if FB_USED
  if (fbOn()) { fbStroke(x, y, x, y, r, dim(c)); return; }
#endif
  k10.canvas->canvasCircle(x, y, r, dim(c), dim(c), true);
}

// 선 긋기. w 는 굵기
static void line(int x1, int y1, int x2, int y2, uint32_t c, int w = 4) {
#if FB_USED
  if (fbOn()) { fbStroke(x1, y1, x2, y2, w / 2.0f, dim(c)); return; }
#endif
#if KOREAN_TEXT
  gLineW = w;
#endif
  k10.canvas->canvasSetLineWidth(w);
  k10.canvas->canvasLine(x1, y1, x2, y2, dim(c));
}

// 화면 전체 지우기
static void clearScreen() {
  if (!fbOn()) k10.canvas->canvasClear();   // 밑그림을 쓰면 그림판을 비우지 않는다 (비우는 순간이 번쩍임으로 보인다)
  fillRect(0, 0, SCR_W, SCR_H, C_BG);
}

// 색 불빛 3개를 한 색으로. 0x000000 이면 끈다.
// 녹음하는 동안에는 어느 화면이 무슨 색을 켜든 빨간 불이 이긴다 (녹음 중임을 어디서나 알 수 있게).
static uint32_t gLedNow = 0xFFFFFFFF;
static uint32_t gLedWant = 0x000000;   // 화면이 켜 달라고 한 색
static bool gLedRec = false;           // 녹음 중
static void led(uint32_t color) {
  gLedWant = color;
  uint32_t show = gLedRec ? 0xFF0000 : color;
  if (show == gLedNow) return;
  gLedNow = show;
  k10.rgb->write(-1, show);
}
static void ledRecording(bool on) {
  if (on == gLedRec) return;
  gLedRec = on;
  led(gLedWant);
}

// 표정 화면 맨 위 가운데의 카메라 점: 0 = 카메라 꺼짐(안 그림) · 1 = 찾는 중(회색) · 2 = 얼굴이 보임(초록) · 3 = 등록한 얼굴(분홍)
static uint8_t gCamMark = 0;

// 소리 3단계 (가이드: 켜기 · 조용히 · 끄기). K10에는 음량 명령이 없어서 소리 길이·횟수로 나눈다.
//   0 끄기 = 소리 없음 (화면·불빛만) · 1 조용히 = 짧은 소리 한 번 · 2 켜기 = 두 번
//   밤(NIGHT_START_HOUR~NIGHT_END_HOUR)에는 NIGHT_MUTE 가 1이면 끄기와 같다. 알람만 ALARM_AT_NIGHT 로 따로 정한다.
// 설정 이름을 SOUND_MODE_START 에서 PET_SOUND 로 바꿨다. 예전 config.h 에는 SOUND_MODE_START 1(조용히)이 남아 있어서,
// 소리를 끈 뒤에도 그 파일을 쓰면 버튼을 누를 때마다 "삐" 소리가 났다. 이제 예전 값은 보지 않는다.
#ifndef PET_SOUND
#define PET_SOUND 0
#endif
static uint8_t gSoundMode = PET_SOUND;
static bool isNight();                  // pet_mood.h 에 있다
static unsigned long gLastBeepAt = 0;   // 펫이 자기 소리에 반응하지 않게

static const char *soundModeName(uint8_t m) {
  return m == 0 ? T("끄기", "OFF") : m == 1 ? T("조용히", "QUIET") : T("켜기", "ON");
}

static void playChirp(int freq, uint8_t mode) {
  if (mode == 0) return;
  music.playTone(freq, 2000);                       // 8000 = 한 박. 2000 = 짧게
  if (mode == 2) music.playTone(freq * 5 / 4, 2000);
  gLastBeepAt = millis();
}

// 짧은 소리. 숫자는 음 높이(Hz). 소리 단계와 밤을 따른다.
static void beep(int freq) {
  if (NIGHT_MUTE && isNight()) return;
  playChirp(freq, gSoundMode);
}

// 알람 소리: 펫 소리가 끄기여도 울린다 (크기는 config.h 의 ALARM_SOUND). 밤에는 ALARM_AT_NIGHT 가 1일 때만.
#ifndef ALARM_SOUND
#define ALARM_SOUND 2
#endif
static void alarmBeep(int freq) {
  if (isNight() && !ALARM_AT_NIGHT) return;
  playChirp(freq, ALARM_SOUND >= 2 ? 2 : 1);
}

// 화면 아래 점들 (켜진 화면 수만큼). 지금 화면은 흰색, 밝은 바탕(light)이면 딥그린.
static void drawDots(const bool *enabled, int current, bool light = false) {
  int n = 0;
  for (int i = 0; i < SCR_COUNT; i++) if (enabled[i]) n++;
  if (n < 2) return;
  int gap = 16;
  int x = (SCR_W - (n - 1) * gap) / 2;
  for (int i = 0; i < SCR_COUNT; i++) {
    if (!enabled[i]) continue;
    fillCircle(x, SCR_H - 12, i == current ? 4 : 3, i == current ? (light ? C_NIGHT : C_WHITE) : (light ? C_LINE : 0x3A3F48));
    x += gap;
  }
}

static String two(int n) { return (n < 10 ? "0" : "") + String(n); }

// 모서리가 둥근 상자 (K10 그리기 함수에는 없어서 사각형 2개 + 원 4개로 그린다)
static void roundRect(int x, int y, int w, int h, int r, uint32_t c) {
  if (r * 2 > h) r = h / 2;
  if (r * 2 > w) r = w / 2;
  fillRect(x + r, y, w - 2 * r, h, c);
  fillRect(x, y + r, w, h - 2 * r, c);
  fillCircle(x + r, y + r, r, c);
  fillCircle(x + w - 1 - r, y + r, r, c);
  fillCircle(x + r, y + h - 1 - r, r, c);
  fillCircle(x + w - 1 - r, y + h - 1 - r, r, c);
}

// 큰 숫자 (08:04 같은 시각). 한글 점 글꼴은 24 크기까지라 막대 7개로 숫자를 그린다.
//   w·h = 숫자 한 개 크기, t = 굵기. 돌려주는 값 = 그린 너비
static void drawSegDigit(int d, int x, int y, int w, int h, int t, uint32_t c) {
  static const uint8_t SEG[10] = { 0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F };   // abcdefg
  uint8_t m = (d >= 0 && d <= 9) ? SEG[d] : 0x40;
  int hh = h / 2;
  if (d == 7) {                     // 7 은 비스듬한 선으로 (막대 7개로 그리면 "ㄱ" 처럼 보여서)
    roundRect(x, y, w, t, t / 2, c);
    line(x + w - t / 2, y + t / 2, x + w / 3, y + h - t / 2, c, t);
    return;
  }
  if (m & 0x01) roundRect(x, y, w, t, t / 2, c);                     // a 위
  if (m & 0x02) roundRect(x + w - t, y, t, hh + t / 2, t / 2, c);      // b 오른쪽 위
  if (m & 0x04) roundRect(x + w - t, y + hh - t / 2, t, hh + t / 2, t / 2, c);   // c 오른쪽 아래
  if (m & 0x08) roundRect(x, y + h - t, w, t, t / 2, c);               // d 아래
  if (m & 0x10) roundRect(x, y + hh - t / 2, t, hh + t / 2, t / 2, c);   // e 왼쪽 아래
  if (m & 0x20) roundRect(x, y, t, hh + t / 2, t / 2, c);              // f 왼쪽 위
  if (m & 0x40) roundRect(x, y + hh - t / 2, w, t, t / 2, c);          // g 가운데
}

static int bigNumWidth(const String &s, int w, int t) {
  int n = 0;
  for (unsigned i = 0; i < s.length(); i++) n += s[i] == ':' ? t * 2 + 4 : w + t;
  return n - t;
}

static void drawBigNum(const String &s, int cx, int y, int w, int h, int t, uint32_t c) {
  int x = cx - bigNumWidth(s, w, t) / 2;
  for (unsigned i = 0; i < s.length(); i++) {
    char ch = s[i];
    if (ch == ':') {
      fillRect(x + 2, y + h / 3 - t / 2, t, t, c);
      fillRect(x + 2, y + h * 2 / 3 - t / 2, t, t, c);
      x += t * 2 + 4;
    } else {
      drawSegDigit(ch - '0', x, y, w, h, t, c);
      x += w + t;
    }
  }
}

// 지금 몇 시 몇 분 (하루 중 분). 테스트 모드는 예시 시각을 쓴다. 모르면 -1
static int gFakeClockMin = -1;
static int nowMinOfDay() {
  if (gFakeClockMin >= 0) return gFakeClockMin;
  struct tm t;
  if (!getLocalTime(&t, 0)) return -1;
  return t.tm_hour * 60 + t.tm_min;
}
static String hhmm(int m) { m = ((m % 1440) + 1440) % 1440; return two(m / 60) + ":" + two(m % 60); }

// 화면 맨 위 작은 이름표
static void drawTag(const char *name) {
  text(name, 8, 6, C_GREY, 16);
}

