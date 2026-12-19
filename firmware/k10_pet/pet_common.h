// 여러 화면이 같이 쓰는 도구: 색, 글자, 불빛, 소리, 화면 아래 점 6개
#pragma once

// 화면 크기 (세로로 든 방향)
static const int SCR_W = 240;
static const int SCR_H = 320;

// 화면 번호. 가이드의 "화면 6개" 순서와 같다.
enum ScreenId { SCR_FACE = 0, SCR_CLOCK, SCR_ARRIVAL, SCR_RECORDER, SCR_TALK, SCR_LYRICS, SCR_COUNT };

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

// 점 글꼴로 그린다. 한 줄씩 이어진 점을 가는 사각형 하나로 그려서 그리는 횟수를 줄인다.
static void koDraw(const String &s, int x, int y, uint32_t color, int size) {
  const KoFont &f = size >= 24 ? KO_FONT24 : KO_FONT16;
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
        if (on && run < 0) run = c;
        if (!on && run >= 0) {
          k10.canvas->canvasRectangle(x + run, yy + r, c - run, 1, color, color, true);
          run = -1;
        }
      }
    }
    x += g->w;
  }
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
  k10.canvas->canvasRectangle(x, y, w, h, dim(c), dim(c), true);
}

static void fillCircle(int x, int y, int r, uint32_t c) {
  k10.canvas->canvasCircle(x, y, r, dim(c), dim(c), true);
}

// 선 긋기. w 는 굵기
static void line(int x1, int y1, int x2, int y2, uint32_t c, int w = 4) {
  k10.canvas->canvasSetLineWidth(w);
  k10.canvas->canvasLine(x1, y1, x2, y2, dim(c));
}

// 화면 전체 지우기
static void clearScreen() {
  k10.canvas->canvasClear();
  fillRect(0, 0, SCR_W, SCR_H, C_BG);
}

// 색 불빛 3개를 한 색으로. 0x000000 이면 끈다.
static uint32_t gLedNow = 0xFFFFFFFF;
static void led(uint32_t color) {
  if (color == gLedNow) return;
  gLedNow = color;
  k10.rgb->write(-1, color);
}

// 짧은 소리. 숫자는 음 높이(Hz).
static unsigned long gLastBeepAt = 0;   // 펫이 자기 소리에 반응하지 않게
static void beep(int freq) {
  music.playTone(freq, 2000);
  gLastBeepAt = millis();
}

// 화면 아래 점들 (켜진 화면 수만큼). 지금 화면은 흰색.
static void drawDots(const bool *enabled, int current) {
  int n = 0;
  for (int i = 0; i < SCR_COUNT; i++) if (enabled[i]) n++;
  if (n < 2) return;
  int gap = 16;
  int x = (SCR_W - (n - 1) * gap) / 2;
  for (int i = 0; i < SCR_COUNT; i++) {
    if (!enabled[i]) continue;
    fillCircle(x, SCR_H - 12, i == current ? 4 : 3, i == current ? C_WHITE : 0x3A3F48);
    x += gap;
  }
}

// 화면 맨 위 작은 이름표
static void drawTag(const char *name) {
  text(name, 8, 6, C_GREY, 16);
}

static String two(int n) { return (n < 10 ? "0" : "") + String(n); }
