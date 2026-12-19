// 화면 6 · 가사 큐브 (만드는 순서 7번)
// config.h 의 단어를 한 번에 하나씩 크게 띄운다. 화면 위에 투명 큐브를 올리면 글자가 큐브 안에 떠 보인다.
// A = 멈춤 / 다시 재생. 노래와 박자를 맞추는 것은 나중 단계(폰이 글자를 보내야 함)라 여기에는 없다.
#pragma once

static const char *LYRICS[] = LYRIC_WORDS;
static const int LYRIC_N = sizeof(LYRICS) / sizeof(LYRICS[0]);
static int gLyricI = 0;
static bool gLyricPlay = true;
static unsigned long gLyricAt = 0;

static void lyricsDraw() {
  drawTag("LYRIC CUBE");
  String w = LYRICS[gLyricI % LYRIC_N];
  // 가장 큰 글꼴(24)을 한 칸 어긋나게 두 번 찍어 굵게 보이게 한다
  textCenter(w, 140, C_WHITE, 24);
  textCenter(w, 141, C_WHITE, 24);
  textCenter(gLyricPlay ? "PLAYING" : "PAUSED", 268, C_GREY, 16);
}

static bool lyricsTick() {
  if (!gLyricPlay) return false;
  if (millis() - gLyricAt >= LYRIC_MS) {
    gLyricAt = millis();
    gLyricI = (gLyricI + 1) % LYRIC_N;
    return true;
  }
  return false;
}

// A = 멈춤 / 다시 재생
static void lyricsActionA() {
  gLyricPlay = !gLyricPlay;
  gLyricAt = millis();
}
