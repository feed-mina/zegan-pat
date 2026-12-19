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

// 글자 쓰기. size 는 16 또는 24. (K10 기본 글꼴은 영어·숫자·중국어만 보인다. 한글은 안 보인다.)
static void text(const String &s, int x, int y, uint32_t color, int size = 16) {
  k10.canvas->canvasText(s, x, y, dim(color),
                         size >= 24 ? k10.canvas->eCNAndENFont24 : k10.canvas->eCNAndENFont16,
                         50, false);
}

// 가운데 맞춤 글자 (글자 폭은 대략 크기의 절반으로 계산)
static void textCenter(const String &s, int y, uint32_t color, int size = 16) {
  int w = s.length() * (size / 2);
  int x = (SCR_W - w) / 2;
  if (x < 0) x = 0;
  text(s, x, y, color, size);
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
static void beep(int freq) {
  music.playTone(freq, 2000);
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
