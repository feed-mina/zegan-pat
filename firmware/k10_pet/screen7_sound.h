// 화면 7 · 소리 (재간이 가이드 2단계)
// 켜기 · 조용히 · 끄기 3단계. A 를 누를 때마다 바뀌고, 바뀐 단계로 소리를 한 번 들려준다.
// 밤에는 끄기(NIGHT_MUTE), 정한 알람은 밤에도(ALARM_AT_NIGHT) 를 함께 보여 준다.
#pragma once

static uint8_t gSoundDrawn = 255;

static void drawToggle(int x, int y, bool on) {
  roundRect(x, y, 40, 22, 11, on ? 0x6BA368 : 0xD6D0BC);
  fillCircle(on ? x + 29 : x + 11, y + 11, 8, C_WHITE);
}

static void soundDraw() {
  fillRect(0, 0, SCR_W, SCR_H, C_CREAM);
  text(T("소리", "SOUND"), 20, 34, C_NIGHT, 24);

  // 켜기 · 조용히 · 끄기 (가운데 = 고른 것)
  roundRect(16, 70, 208, 38, 19, 0xE9E3CF);
  static const uint8_t ORDER[3] = { 2, 1, 0 };   // 화면 순서: 켜기 조용히 끄기
  for (int i = 0; i < 3; i++) {
    uint8_t m = ORDER[i];
    int cx = 51 + i * 69;
    if (m == gSoundMode) roundRect(cx - 32, 74, 64, 30, 15, C_YEL);
    textCenterAt(soundModeName(m), cx, 81, m == gSoundMode ? C_NIGHT : C_MUTED, 16);
  }

  // 설정 줄 (config.h 값을 보여 준다)
  roundRect(16, 122, 208, 160, 16, C_LINE);
  roundRect(17, 123, 206, 158, 15, C_WHITE);
  text(T("밤에는 끄기", "MUTE AT NIGHT"), 30, 134, C_NIGHT, 16);
  text(two(NIGHT_START_HOUR) + ":00 ~ " + two(NIGHT_END_HOUR) + ":00", 30, 154, C_GREY, 16);
  drawToggle(170, 140, NIGHT_MUTE);
  fillRect(30, 180, 180, 1, 0xF0EBDC);
  text(T("알람은 밤에도", "ALARM AT NIGHT"), 30, 190, C_NIGHT, 16);
  text(T("정한 시각엔 울림", "AT SET TIME"), 30, 210, C_GREY, 16);
  drawToggle(170, 196, ALARM_AT_NIGHT);
  fillRect(30, 236, 180, 1, 0xF0EBDC);
  text(T("다음 알람", "NEXT ALARM"), 30, 246, C_NIGHT, 16);
  String nx = alarmNextText();
  text(nx, 210 - textWidth(nx), 246, C_GREY, 16);

  textCenter(T("A: 소리 바꾸기", "A: CHANGE"), 286, C_MUTED, 16);
  gSoundDrawn = gSoundMode;
}

static bool soundTick() { return gSoundDrawn != gSoundMode; }

// A = 켜기 → 조용히 → 끄기 → 켜기 …  바뀐 단계로 들려준다 (밤이어도 들려줌: 직접 누른 것이라)
static void soundActionA() {
  gSoundMode = gSoundMode == 2 ? 1 : gSoundMode == 1 ? 0 : 2;
  playChirp(1175, gSoundMode);
  Serial.printf("[sound] mode %d\n", gSoundMode);
}
