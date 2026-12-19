// 화면 1 · 표정 (만드는 순서 1번)
// 흔들면 놀람, 어두우면 졸림, 얼굴이 보이면 반김(카메라 켰을 때), A = 쓰다듬기
#pragma once

enum Mood { MOOD_NORMAL = 0, MOOD_HAPPY, MOOD_SLEEP, MOOD_SHOCK, MOOD_PET };
static Mood gMood = MOOD_NORMAL;
static Mood gMoodDrawn = (Mood)255;
static unsigned long gMoodUntil = 0;     // 놀람·쓰다듬기 표정이 끝나는 시각
static unsigned long gNextBlink = 0;
static bool gBlink = false;
static unsigned long gFaceSensorAt = 0;
static bool gSawFace = false;

#if USE_CAMERA_FACE
#include "AIRecognition.h"
AIRecognition ai;
#endif

static void faceSetup() {
#if USE_CAMERA_FACE
  ai.initAi();
  k10.initBgCamerImage();
  k10.setBgCamerImage(false);   // 카메라 영상은 화면에 띄우지 않고 얼굴만 찾는다 (실제 동작은 미확인)
  ai.switchAiMode(ai.Face);
#endif
}

static const char *moodName(Mood m) {
  switch (m) {
    case MOOD_HAPPY: return "HAPPY TO SEE YOU";
    case MOOD_SLEEP: return "SLEEPY";
    case MOOD_SHOCK: return "WHOA!";
    case MOOD_PET:   return "THAT FEELS NICE";
    default:         return "HELLO";
  }
}

static void faceDraw() {
  const int cy = 140;
  uint32_t eyeC = C_WHITE;
  if (gMood == MOOD_SLEEP || gBlink) {
    // 감은 눈: 가로줄
    fillRect(52, cy - 3, 46, 7, eyeC);
    fillRect(142, cy - 3, 46, 7, eyeC);
  } else if (gMood == MOOD_HAPPY || gMood == MOOD_PET) {
    // 웃는 눈: 반달
    fillCircle(75, cy, 24, eyeC);
    fillCircle(165, cy, 24, eyeC);
    fillRect(48, cy, 56, 28, C_BG);
    fillRect(138, cy, 56, 28, C_BG);
  } else if (gMood == MOOD_SHOCK) {
    // 놀란 눈: 크게
    fillCircle(75, cy, 30, eyeC);
    fillCircle(165, cy, 30, eyeC);
    fillCircle(75, cy, 10, C_BG);
    fillCircle(165, cy, 10, C_BG);
  } else {
    fillCircle(75, cy, 22, eyeC);
    fillCircle(165, cy, 22, eyeC);
  }

  // 입
  if (gMood == MOOD_SHOCK) {
    fillCircle(120, 225, 16, C_WHITE);
    fillCircle(120, 225, 9, C_BG);
  } else if (gMood == MOOD_SLEEP) {
    fillRect(105, 222, 30, 5, C_GREY);
    text("z", 196, 92, C_GREY, 16);
    text("Z", 210, 70, C_GREY, 24);
  } else if (gMood == MOOD_HAPPY || gMood == MOOD_PET) {
    fillCircle(120, 212, 26, C_PINK);
    fillRect(90, 186, 60, 26, C_BG);
  } else {
    fillRect(100, 220, 40, 6, C_WHITE);
  }

  // 볼
  if (gMood == MOOD_PET) {
    fillCircle(40, 190, 12, C_PINK);
    fillCircle(200, 190, 12, C_PINK);
  }
  textCenter(moodName(gMood), 268, C_GREY, 16);
  gMoodDrawn = gMood;
}

// 센서를 읽어 기분을 정한다. 바뀌면 true (다시 그려야 함)
static bool faceTick() {
  unsigned long now = millis();
  bool changed = false;

  // 눈 깜빡이기
  if (now >= gNextBlink) {
    gBlink = !gBlink;
    gNextBlink = now + (gBlink ? 150 : 2500 + random(0, 2500));
    if (gMood == MOOD_NORMAL) changed = true;
  }

  if (now - gFaceSensorAt >= 150) {
    gFaceSensorAt = now;
    int strength = k10.getStrength();
    if (strength > SHAKE_STRENGTH && gMood != MOOD_SHOCK) {
      gMood = MOOD_SHOCK;
      gMoodUntil = now + 1500;
      led(C_AMBER);
      beep(880);
    }
#if USE_CAMERA_FACE
    gSawFace = ai.isDetectContent(AIRecognition::Face);
#endif
  }

  if (gMoodUntil && now >= gMoodUntil) { gMoodUntil = 0; gMood = MOOD_NORMAL; led(0x000000); }

  if (!gMoodUntil) {
    uint16_t lux = k10.readALS();
    Mood want = MOOD_NORMAL;
    if (gSawFace) want = MOOD_HAPPY;
    else if (lux < DARK_LUX) want = MOOD_SLEEP;
    gMood = want;
  }

  if (gMood != gMoodDrawn) changed = true;
  return changed;
}

// A = 쓰다듬기
static void faceActionA() {
  gMood = MOOD_PET;
  gMoodUntil = millis() + 1500;
  led(C_PINK);
  beep(784);
  beep(1047);
}
