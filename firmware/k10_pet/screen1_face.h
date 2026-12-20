// 화면 1 · 표정 · 재간이 (가이드 2판 1~4단계, 얼굴 그림은 재간이 가이드 1단계)
//   1단계 얼굴 9개 + 눈 깜빡임 + 작은 딴짓(옆 보기·하품) + 기분·에너지
//   2단계 방 날씨 → 컨디션 (더움 땀방울, 습함 축 처진 눈, 추움 덜덜, 쾌적 콧노래)
//   3단계 자세·흔들기 놀이 (뒤집으면 어지럼, 살살 5번 스르르, 세게 깜짝)
//   잠: SLEEP_AFTER_SEC 초 동안 버튼·움직임·큰 소리가 없으면 잠들고, 만지거나 움직이면 깬다.
//       눕혀 놓아도 눈을 뜬다 (LYING_SLEEPS 1 이면 예전처럼 눕히면 바로 잠)
//   4단계 큰 이벤트 (5분 가만히 → 기지개·꾸벅꾸벅, 15~40분마다 벌레 쫓기·혼잣말·콧노래)
// A = 쓰다듬기. 모든 움직임은 시계만 보고, 멈추고 기다리지 않는다.
#pragma once

#if USE_CAMERA_FACE
#include "AIRecognition.h"
AIRecognition ai;
#endif
static bool gSawFace = false;

// ---------------------------------------------------------------------
// 지금 얼굴
//   바탕 표정: 자세·밝기·기분·에너지로 정한다 (gBase)
//   잠깐 반응: 쓰다듬기·깜짝·스르르처럼 몇 초만 (gReact)
// ---------------------------------------------------------------------
static Face gBase = F_CURIOUS;
static bool gBaseFromEnergy = false;     // 에너지가 낮아서 졸린가
static Face gReact = F_HAPPY;
static unsigned long gReactUntil = 0;
static const char *gReactCaption = "";
static uint32_t gReactLed = 0;
static bool gReactHearts = false;     // 반응 중 하트 눈
static int gReactDx = 0;              // 반응 중 눈을 옆으로 (소리 난 쪽 보기)

// 나랑 주고받기
#if FAST_TEST
static const unsigned long MISS_MS = 2 * MIN_MS;
#else
static const unsigned long MISS_MS = MISS_MIN * MIN_MS;
#endif
static unsigned long gLastTouchAt = 0;   // 마지막으로 만진(쓰다듬기·들기) 시각
static unsigned long gLastPetAt = 0;
static int gPetStreak = 0;
static int gMornDay = -1, gEveDay = -1;

static Face gShown = F_COUNT;            // 마지막으로 그린 얼굴
static Room gRoomShown = ROOM_UNKNOWN;
static bool gDimShown = false;
static uint16_t gBarsShown = 0;
static unsigned long gBaseAt = 0;
static unsigned long gLastInputAt = 0;
static bool gNap = false;                // 가만히 둬서 잠든 중
static const unsigned long SLEEP_AFTER_MS = (unsigned long)SLEEP_AFTER_SEC * 1000UL;

// 깜빡임
static bool gBlinking = false;
static unsigned long gBlinkAt = 0, gBlinkGap = 3000;
static const unsigned long BLINK_MS = 150;

// 작은 딴짓 (8~15초마다 옆 보기 1.2초, 하품 2초)
enum Idle { IDLE_NONE = 0, IDLE_LOOK_LEFT, IDLE_LOOK_RIGHT, IDLE_YAWN };
static Idle gIdle = IDLE_NONE;
static unsigned long gIdleAt = 0, gIdleGap = 10000, gIdleLen = 0;

// 덜덜 (추운 방)
static unsigned long gShiverAt = 0;
static bool gShiverLeft = false;

// 큰 이벤트
static Extra gEvent = EX_NONE;
static unsigned long gEventStart = 0, gEventLen = 0, gEventFrameAt = 0;
static unsigned long gNextQuietAt = 0, gNextBigAt = 0;
static const char *gBubble = "";
static String gRunCaption = "";          // 나갈 때 알림 글 ("LEAVE NOW! BUS 7016")
static bool gRunBlink = false;
static const char *TALK_LINES[] = {
  T("음... 심심해", "I'M A BIT BORED"), T("간식 시간인가?", "IS IT SNACK TIME?"), T("오늘 뭐 했어?", "WHAT DID YOU DO TODAY?"),
  T("나 좀 봐 줘~", "LOOK AT ME~"), T("랄라라~", "LA LA LA"), T("같이 놀래?", "WANNA PLAY?"),
};
static const int TALK_N = sizeof(TALK_LINES) / sizeof(TALK_LINES[0]);

// ---------------------------------------------------------------------
// 작은 도구
// ---------------------------------------------------------------------
// 눕혀서 재우는 중인가 (LYING_SLEEPS 1 일 때만. 0 이면 눕혀도 평소와 같다)
static bool lyingSleeps() { return LYING_SLEEPS && gPosture == POSTURE_LYING_FLAT; }
static bool quietNow() { return (NIGHT_MUTE && isNight()) || lyingSleeps(); }   // 밤·눕혀 재움 = 소리 끔 (소리 단계는 beep 이 따른다)
static void petBeep(int f) { if (!quietNow()) beep(f); }

static Face currentFace() { return gReactUntil ? gReact : gBase; }

static bool canBlink(Face f) { return f == F_CURIOUS || f == F_SURPRISED || f == F_GRUMPY || f == F_THINKING; }
static bool canIdle(Face f) { return f == F_CURIOUS || f == F_HAPPY; }

static void resetBlinkIdle(unsigned long now) {
  gBlinking = false;
  gBlinkAt = now;
  gBlinkGap = random(2000, 5001);
  gIdle = IDLE_NONE;
  gIdleAt = now;
  gIdleGap = random(8000, 15001);
}

static void scheduleQuiet(unsigned long now) {
  unsigned long gap = QUIET_MS;
  if (gEnergy < 40) gap /= 2;            // 에너지가 낮을수록 자주
  gNextQuietAt = now + gap;
}

static void scheduleBig(unsigned long now) {
  gNextBigAt = now + (unsigned long)random((long)BIG_EVENT_MIN_MS, (long)BIG_EVENT_MAX_MS + 1);
}

static void noteInput(unsigned long now) {
  gLastInputAt = now;
  gNap = false;                          // 무슨 일이 있으면 잠에서 깬다
  scheduleQuiet(now);
}

static void cancelEvent() { gEvent = EX_NONE; }

// 오래 안 만지다가 만졌나 (보고 싶었어). 부르면 마지막으로 만진 시각을 지금으로
static bool touchMissed(unsigned long now) {
  bool missed = gLastTouchAt != 0 && now - gLastTouchAt >= MISS_MS;
  gLastTouchAt = now;
  return missed;
}

// 오늘 아침·저녁 첫 만남이면 인사말, 아니면 nullptr (시간을 알 때만)
static const char *greetingNow() {
#if GREETINGS
  struct tm t;
  if (!getLocalTime(&t, 0)) return nullptr;
  if (t.tm_hour >= 6 && t.tm_hour < 11 && gMornDay != t.tm_yday) { gMornDay = t.tm_yday; return T("좋은 아침! 잘 잤어?", "GOOD MORNING!"); }
  if (t.tm_hour >= 18 && t.tm_hour < 23 && gEveDay != t.tm_yday) { gEveDay = t.tm_yday; return T("오늘도 수고했어!", "WELCOME BACK!"); }
#endif
  return nullptr;
}

// ---------------------------------------------------------------------
// 화면에 그릴 장면 만들기
// ---------------------------------------------------------------------
static const char *captionFor(const Look &L) {
  switch (L.extra) {
    case EX_STRETCH: return T("으라차차~ 기지개", "STREEETCH~");
    case EX_NOD:     return T("꾸벅... 앗, 안 졸았어", "ZZ... HUH?");
    case EX_BUG:     return T("어? 벌레다!", "A BUG!");
    case EX_HUM:     return T("흥얼흥얼~", "HUM HUM ~");
    case EX_YAWN:    return T("하아암~", "YAWN~");
    case EX_RUN:     return gRunCaption.c_str();
    case EX_TALK:    return "";
    default: break;
  }
  if (gReactUntil) return gReactCaption;
  if (L.face == F_HAPPY || L.face == F_CURIOUS) {
    switch (L.room) {
      case ROOM_HOT:   return T("너무 더워...", "SO HOT...");
      case ROOM_HUMID: return T("끈적끈적해...", "SO STICKY...");
      case ROOM_COLD:  return T("추워... 덜덜", "BRRR...");
      case ROOM_COMFY: return T("방이 딱 좋아~", "NICE ROOM ~");
      default: break;
    }
  }
  switch (L.face) {
    case F_HAPPY:     return gSawFace ? T("앗, 너다! 반가워", "HAPPY TO SEE YOU") : T("기분 최고야!", "HAPPY");
    case F_SURPRISED: return T("깜짝이야!", "WHOA!");
    case F_SLEEPY:
      if (lyingSleeps() || gNap || isNight()) return T("잘 자~ 쿨쿨", "GOOD NIGHT");
      return gBaseFromEnergy ? T("힘이 없어...", "SO TIRED...") : T("졸려...", "SLEEPY");
    case F_GRUMPY:    return T("흥, 기분 별로야", "HMPH");
    case F_SHY:       return "...";
    case F_LISTENING: return T("듣고 있어", "LISTENING");
    case F_THINKING:  return T("음... 생각 중", "HMM?");
    case F_DIZZY:     return T("어지러워~ 내려 줘", "DIZZY...");
    default:          return T("안녕! 나 여기 있어", "HELLO");
  }
}

static Look buildLook() {
  unsigned long now = millis();
  Look L;
  L.face = currentFace();
  L.room = gRoom;
  L.dimmed = lyingSleeps();
  L.closed = gBlinking;
  L.hearts = gReactUntil && gReactHearts;
  if (gReactUntil) L.dx = gReactDx;
  L.extra = gEvent != EX_NONE ? gEvent : (gIdle == IDLE_YAWN ? EX_YAWN : EX_NONE);
  if (gIdle == IDLE_LOOK_LEFT) L.dx = -12;
  if (gIdle == IDLE_LOOK_RIGHT) L.dx = 12;
  if (gRoom == ROOM_COLD && !L.dimmed && L.face != F_SLEEPY && gEvent == EX_NONE) L.dx += gShiverLeft ? -2 : 2;

  unsigned long t = now - gEventStart;
  if (gEvent == EX_BUG) {
    // 오른쪽에서 왼쪽으로 4초 동안 날아간다. 눈이 따라간다.
    L.bugX = 250 - (int)(260UL * t / (gEventLen ? gEventLen : 1));
    L.bugY = 70 + (int)(10 * sinf(t / 180.0f));
    L.dx = clampInt((L.bugX - 120) / 8, -12, 12);
    L.dy = -6;
  } else if (gEvent == EX_NOD) {
    L.dy = ((t / 500) % 2) ? 10 : 0;      // 꾸벅꾸벅
  } else if (gEvent == EX_HUM) {
    L.noteY = 78 - (int)((t / 300) % 3) * 6;   // 음표가 통통
  } else if (gEvent == EX_TALK) {
    L.bubble = gBubble;
  } else if (gEvent == EX_RUN) {
    L.face = F_SURPRISED;                  // 깜짝 놀라 뛰어감
    bool step = (t / 200) % 2;
    L.dx = step ? 6 : -6;
    L.dy = step ? -8 : 0;
  }
  L.caption = captionFor(L);
  return L;
}

static uint32_t ledFor(const Look &L) {
  if (gEvent == EX_RUN) return gRunBlink ? C_ORANGE : 0x000000;   // 주황 불 깜빡깜빡
  if (gReactUntil) return gReactLed;
  if (L.face == F_DIZZY) return C_PURPLE;
  if (L.dimmed || isNight()) return 0x000000;
  if (L.room == ROOM_COLD) return C_BLUE;
  return 0x000000;
}

// 얼굴을 그리고 지금 상태를 기록한다.
// full = true: 본 프로그램이 화면을 통째로 지운 뒤 (화면에 처음 들어올 때)
// full = false: 얼굴 구역만 덮고 다시 그린다
static void showFace(bool full) {
  Look L = buildLook();
  if (full) {
    gFaceNight = isNight();                         // 낮 = 크림 바탕, 밤 = 딥그린 바탕
    fillRect(0, 0, SCR_W, SCR_H, faceBg());
    drawBars();
    drawFaceAll(L);
  } else {
    redrawFace(L);
  }
  gShown = L.face;
  gRoomShown = gRoom;
  gDimShown = L.dimmed;
  gBarsShown = gPetVersion;
  led(ledFor(L));
}

// ---------------------------------------------------------------------
// 바탕 표정 정하기 (0.25초마다)
// ---------------------------------------------------------------------
static Face decideBase() {
  gBaseFromEnergy = false;
  if (gPosture == POSTURE_UPSIDE_DOWN) return F_DIZZY;
  if (lyingSleeps() || gNap) return F_SLEEPY;
  if (isNight() || isDark()) return F_SLEEPY;
  if (gSawFace) return F_HAPPY;
  if (gEnergy < 15) { gBaseFromEnergy = true; return F_SLEEPY; }
  if (gMoodVal < 25) return F_GRUMPY;    // 기분이 많이 낮으면 뾰로통 (제안)
  if (gMoodVal >= 75) return F_HAPPY;
  return F_CURIOUS;
}

static void startReaction(Face f, unsigned long ms, const char *caption, uint32_t ledColor, bool hearts = false, int dx = 0) {
  unsigned long now = millis();
  gReactHearts = hearts;
  gReactDx = dx;
  gReact = f;
  gReactUntil = now + ms;
  gReactCaption = caption;
  gReactLed = ledColor;
  cancelEvent();
  resetBlinkIdle(now);
  noteInput(now);
}

// 자던 펫이 깼다: 오래 안 만졌으면 "보고 싶었어", 아침·저녁 첫 만남이면 인사, 아니면 "안녕! 깼어"
static void wakeUp(unsigned long now) {
  bool missed = touchMissed(now);
  const char *greet = greetingNow();
  if (missed) { changeMood(+5); startReaction(F_HAPPY, 2500, T("보고 싶었어!", "I MISSED YOU!"), C_PINK, true); }
  else if (greet) startReaction(F_HAPPY, 2500, greet, C_PINK);
  else startReaction(F_HAPPY, 1500, T("안녕! 깼어", "HI! I'M UP"), 0x000000);
}

// ---------------------------------------------------------------------
// 큰 이벤트 (4단계)
// ---------------------------------------------------------------------
static bool eventAllowed(bool napping) {
  if (gReactUntil || gPosture == POSTURE_UPSIDE_DOWN || lyingSleeps()) return false;
  if (gBase == F_CURIOUS || gBase == F_HAPPY) return true;
  return napping && gBaseFromEnergy;     // 꾸벅꾸벅은 에너지가 낮아 졸릴 때도
}

static void startEvent(Extra e, unsigned long len) {
  unsigned long now = millis();
  gEvent = e;
  gEventStart = now;
  gEventFrameAt = now;
  gEventLen = len;
  gIdle = IDLE_NONE;
  gBlinking = false;
  if (e == EX_TALK) gBubble = TALK_LINES[random(0, TALK_N)];
  if (e == EX_HUM) petBeep(659);
  Serial.printf("[event] %d\n", (int)e);
}

// 이벤트를 시작·진행·끝냈으면 true (얼굴을 다시 그려야 함)
static bool updateEvents(unsigned long now) {
  if (gEvent != EX_NONE) {
    if (now - gEventStart >= gEventLen) {
      gEvent = EX_NONE;
      resetBlinkIdle(now);
      return true;
    }
    unsigned long frame = gEvent == EX_BUG ? 120 : gEvent == EX_RUN ? 200 : (gEvent == EX_NOD ? 500 : (gEvent == EX_HUM ? 300 : 0));
    if (frame && now - gEventFrameAt >= frame) {
      unsigned long prevSec = (gEventFrameAt - gEventStart) / 1000;
      gEventFrameAt = now;
      if (gEvent == EX_RUN) {
        gRunBlink = !gRunBlink;
        if ((now - gEventStart) / 1000 != prevSec && (now - gEventStart) < 3000) petBeep(1319);   // 처음 3초 동안 1초마다 삑
      }
      if (gEvent == EX_HUM && (now - gEventStart) / 1000 != prevSec) {
        petBeep((now - gEventStart) < 2000 ? 784 : 880);   // 1초마다 한 음
      }
      return true;
    }
    return false;
  }

  // 기분 70 넘고 에너지 40 넘으면 "놀자!" (6단계 가위바위보)
  if (gameMaybeAsk(now, eventAllowed(false))) return false;   // 게임 화면은 gameTick 이 그린다

  // 5분 동안 아무것도 안 하면 기지개 또는 꾸벅꾸벅
  if (now >= gNextQuietAt && now - gLastInputAt >= QUIET_MS) {
    bool nod = gEnergy < 40 || random(0, 2) == 0;
    if (eventAllowed(nod)) {
      startEvent(nod ? EX_NOD : EX_STRETCH, nod ? 3000 : 2500);
      scheduleQuiet(now);
      return true;
    }
  }

  // 15~40분에 한 번 딴짓 하나 (밤에는 소리 없는 벌레 쫓기만)
  if (now >= gNextBigAt) {
    if (eventAllowed(false)) {
      int pick = isNight() ? 0 : random(0, 3);
      if (pick == 0) startEvent(EX_BUG, 4000);
      else if (pick == 1) startEvent(EX_TALK, 3000);
      else startEvent(EX_HUM, 3000);
      scheduleBig(now);
      return true;
    }
    gNextBigAt = now + MIN_MS;           // 지금은 할 때가 아니라서 1분 뒤에 다시 본다
  }
  return false;
}

// ---------------------------------------------------------------------
// 깜빡임과 작은 딴짓 (1단계). 바뀌면 1 = 눈 띠만, 2 = 얼굴 전체
// ---------------------------------------------------------------------
static int updateBlinkIdle(unsigned long now) {
  Face f = currentFace();
  if (gEvent != EX_NONE || gReactUntil) return 0;

  // 작은 딴짓 (깜빡이는 중이면 쉼)
  if (canIdle(f) && !gBlinking) {
    if (gIdle == IDLE_NONE && now - gIdleAt >= gIdleGap) {
      gIdleAt = now;
      int pick = random(0, 3);
      if (gEnergy < 20) pick = random(0, 3) == 0 ? 0 : 2;   // 에너지가 낮으면 하품이 잦다
      if (pick == 0) { gIdle = IDLE_LOOK_LEFT; gIdleLen = 1200; return 1; }
      if (pick == 1) { gIdle = IDLE_LOOK_RIGHT; gIdleLen = 1200; return 1; }
      gIdle = IDLE_YAWN; gIdleLen = 2000;
      return 2;
    }
    if (gIdle != IDLE_NONE && now - gIdleAt >= gIdleLen) {
      bool wasYawn = gIdle == IDLE_YAWN;
      gIdle = IDLE_NONE;
      gIdleAt = now;
      gIdleGap = gEnergy < 20 ? random(4000, 8001) : random(8000, 15001);
      return wasYawn ? 2 : 1;
    }
  }

  // 깜빡임 (딴짓 중이면 쉼)
  if (canBlink(f) && gIdle == IDLE_NONE) {
    if (!gBlinking && now - gBlinkAt >= gBlinkGap) {
      gBlinking = true;
      gBlinkAt = now;
      return 1;
    }
    if (gBlinking && now - gBlinkAt >= BLINK_MS) {
      gBlinking = false;
      gBlinkAt = now;
      gBlinkGap = random(2000, 5001);
      return 1;
    }
  }
  return 0;
}

// ---------------------------------------------------------------------
// 화면 1의 공개 함수 (본 프로그램이 부른다)
// ---------------------------------------------------------------------
static void faceSetup() {
#if USE_CAMERA_FACE
  ai.initAi();
  k10.initBgCamerImage();
  k10.setBgCamerImage(false);   // 카메라 영상은 화면에 띄우지 않고 얼굴만 찾는다 (실제 동작은 미확인)
  ai.switchAiMode(ai.Face);
#endif
  unsigned long now = millis();
  noteInput(now);
  scheduleBig(now);
  resetBlinkIdle(now);
}

// 표정 화면에 들어올 때
static void faceEnter() {
  unsigned long now = millis();
  gameCancel();
  noteInput(now);
  resetBlinkIdle(now);
  cancelEvent();
  gBase = decideBase();
}

// 화면을 통째로 지운 뒤 부른다
static void faceDraw() { showFace(true); }

// 센서와 시계를 보고, 바뀐 구역만 직접 다시 그린다. 화면 전체를 다시 그릴 일은 없어서 늘 false.
static bool faceTick() {
  unsigned long now = millis();
  bool needFace = false, needEyes = false;

  // 낮 ↔ 밤이 바뀌면 바탕색이 달라서 화면을 통째로 다시 그린다
  if (isNight() != gFaceNight) return true;

  // 0) 가위바위보 중이면 게임만 돈다
  if (gameActive()) {
    if (gameTick(now)) { resetBlinkIdle(now); noteInput(now); showFace(false); }
    if (gPetVersion != gBarsShown) { gBarsShown = gPetVersion; redrawBars(); }
    return false;
  }

  // 1) 흔들림 → 자세 (0.1초마다)
  ShakeKind shake;
  bool postureChanged;
  if (motionPoll(shake, postureChanged)) {
    if (shake == SHAKE_HARD) {
      changeMood(-10);
      startReaction(F_SURPRISED, 1500, T("깜짝이야! 살살 해", "WHOA!"), C_AMBER);
      petBeep(880);
      needFace = true;
    } else if (shake == SHAKE_LULLED) {
      changeMood(+3);
      startReaction(F_SLEEPY, 8000, T("스르르... 쿨쿨", "ZZZ..."), 0x000000);   // 아기 어르듯 → 스르르 잠
      needFace = true;
    }
    if (postureChanged) {
      bool wasAsleep = gPetAsleep;
      noteInput(now);
      cancelEvent();
      gPetAsleep = lyingSleeps();
      if (gPosture == POSTURE_UPSIDE_DOWN) changeMood(-5);
      if (wasAsleep && gPosture != POSTURE_UPSIDE_DOWN && !lyingSleeps()) wakeUp(now);   // 자던 펫을 들거나 눕힘
      needFace = true;
    } else if (shake == SHAKE_NONE && gShakePower >= WAKE_MOVE_G) {
      // 살짝 들거나 건드림: 자고 있으면 깨고, 깨어 있으면 잠드는 시간을 미룬다
      if (gNap) { wakeUp(now); needFace = true; }
      else noteInput(now);
    }
  }

  // 1-1) 박수·큰 소리 → 소리 난 쪽을 봄
  if (soundTick(now) && !gReactUntil && gEvent == EX_NONE && !quietNow() && gPosture != POSTURE_UPSIDE_DOWN) {
    startReaction(F_SURPRISED, 1500, T("응? 무슨 소리야?", "WHAT WAS THAT?"), 0x000000, false, random(0, 2) ? 12 : -12);
    needFace = true;
  }

#if USE_CAMERA_FACE
  static unsigned long camAt = 0;
  if (now - camAt >= 300) { camAt = now; gSawFace = ai.isDetectContent(AIRecognition::Face); }
#endif

  // 2) 잠깐 반응이 끝났나
  if (gReactUntil && now >= gReactUntil) {
    gReactUntil = 0;
    resetBlinkIdle(now);
    needFace = true;
  }

  // 3) 바탕 표정 (0.25초마다)
  if (now - gBaseAt >= 250) {
    gBaseAt = now;
    // 가만히 둔 지 SLEEP_AFTER_SEC 초가 넘으면 잠든다 (반응·이벤트 중, 뒤집힌 중에는 아님)
    gNap = SLEEP_AFTER_SEC > 0 && !gReactUntil && gEvent == EX_NONE && gPosture != POSTURE_UPSIDE_DOWN && now - gLastInputAt >= SLEEP_AFTER_MS;
    gPetAsleep = gNap || lyingSleeps();
    Face b = decideBase();
    if (b != gBase) {
      gBase = b;
      if (!(gBase == F_CURIOUS || gBase == F_HAPPY) && !gBaseFromEnergy) cancelEvent();
      resetBlinkIdle(now);
    }
  }
  if (currentFace() != gShown || gRoom != gRoomShown || lyingSleeps() != gDimShown) needFace = true;

  // 4) 큰 이벤트
  if (!needFace && updateEvents(now)) needFace = true;

  // 5) 깜빡임 · 작은 딴짓
  if (!needFace) {
    int r = updateBlinkIdle(now);
    if (r == 2) needFace = true;
    else if (r == 1) needEyes = true;
  }

  // 6) 추운 방이면 덜덜 (눈 띠만)
  if (!needFace && gRoom == ROOM_COLD && gEvent == EX_NONE && !gPetAsleep && now - gShiverAt >= 150) {
    gShiverAt = now;
    gShiverLeft = !gShiverLeft;
    needEyes = true;
  }

  // 7) 그리기
  if (needFace) showFace(false);
  else if (needEyes) redrawEyes(buildLook());
  if (gPetVersion != gBarsShown) { gBarsShown = gPetVersion; redrawBars(); }
  return false;
}

// A = 쓰다듬기 (기분 +5). 바로 다시 그려서 반응을 보여 준다.
static void faceActionA() {
  if (gameActive()) { gameOnA(); return; }   // 게임 중 A = 가위 (또는 "놀자" 수락)
  if (gEvent == EX_RUN) {                     // 나갈 때 알림을 봤다는 표시
    startReaction(F_HAPPY, 1500, T("응, 다녀와!", "OK, GO GO!"), C_GREEN);
    showFace(false);
    return;
  }
  unsigned long now = millis();
  bool missed = touchMissed(now);
  gPetStreak = (gLastPetAt != 0 && now - gLastPetAt <= PET_STREAK_MS) ? gPetStreak + 1 : 1;
  gLastPetAt = now;
  const char *greet = greetingNow();
  static const char *NICE[] = { T("좋아!", "THAT FEELS NICE"), T("헤헤, 간지러워", "HEHE"), T("기분 좋아~", "I LIKE THAT") };

  if (missed) {                         // 오래 안 만지다가 다시 만짐
    changeMood(+5);
    startReaction(F_HAPPY, 2500, T("보고 싶었어!", "I MISSED YOU!"), C_PINK, true);
  } else if (greet) {                   // 아침·저녁 첫 만남
    changeMood(+5);
    startReaction(F_HAPPY, 2500, greet, C_PINK);
  } else if (gPetStreak >= 5) {         // 연속 쓰다듬기 5번 넘게
    changeMood(+2);
    startReaction(F_HAPPY, 2000, T("너무 좋아!! 사랑해", "I LOVE IT!!"), C_PINK, true);
  } else if (gPetStreak >= 3) {         // 연속 3~4번
    changeMood(+2);
    startReaction(F_HAPPY, 1800, T("더 해 줘~", "MORE PLEASE~"), C_PINK, true);
  } else {
    changeMood(+5);
    startReaction(gMoodVal < 25 ? F_SHY : F_HAPPY, 1500, NICE[random(0, 3)], C_PINK);
  }
  showFace(false);
  int base = 784 + (gPetStreak > 5 ? 5 : gPetStreak) * 60;   // 연속일수록 소리가 높아짐
  petBeep(base);
  petBeep(base + 263);
}

// B 짧게 (게임 중일 때만 본 프로그램이 넘겨 준다): 보, 또는 "다음에"
static void faceActionB() {
  gameOnB();
  if (!gameActive()) showFace(false);
}

// 나갈 때가 됐다: 펫이 뛰며 알린다 (본 프로그램이 표정 화면으로 옮긴 뒤 부른다). 8초 동안
static void faceLeaveAlert(const String &label) {
  gameCancel();
  gReactUntil = 0;
  gRunCaption = T("지금 나가야 해! ", "LEAVE NOW! ") + label;
  gRunBlink = true;
  startEvent(EX_RUN, 8000);
  noteInput(millis());
  petBeep(1319);
}
