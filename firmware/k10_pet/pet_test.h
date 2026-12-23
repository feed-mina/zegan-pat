// 테스트 모드 (재간이 가이드 "테스트 모드로 화면 하나씩 확인하기")
//   config.h 의 TEST_MODE 를 1로 하고 올리면, 카메라·와이파이·시각을 기다리지 않고
//   화면 17장을 버튼으로 하나씩 넘겨 본다. 버스·알람은 예시 값으로 보여 준다.
//     B 짧게 = 다음 화면 · A 짧게 = 그 화면의 소리·불빛 다시 · B 1초 = 처음 화면
//   시리얼 모니터(115200)에 "[TEST 3/17] 쓰다듬기 · 실제: A 짧게 · 확인: …" 처럼 찍힌다.
//   브라우저 시험판(Me 저장소)의 테스트 모드와 같은 순서다.
#pragma once

enum TestKind { TK_FACE, TK_TRIP, TK_ARRIVE, TK_ALARM, TK_SOUND };

struct TestScreen {
  const char *name;
  const char *when;      // 실제로는 언제 나오나
  const char *check;     // 무엇을 확인하나
  TestKind kind;
  Face face;
  const char *caption;
  bool hearts, closed, night;
  int8_t sound;          // 소리 화면에서 보일 단계 (-1 = 그대로)
};

static const TestScreen TESTS[] = {
  { T("켜기 · 와이파이 연결", "BOOT"),        T("전원을 켜면 처음 2~5초", "FIRST 2-5 S"),           T("말풍선 글자가 잘리지 않는지", "BUBBLE FITS"), TK_FACE, F_SLEEPY, T("와이파이 연결 중...", "CONNECTING..."), false, true, false, -1 },
  { T("기본 얼굴", "FACE"),                   T("평소", "NORMAL"),                                 T("눈 깜빡임, 몸이 화면 가운데", "CENTERED"),      TK_FACE, F_CURIOUS, "", false, false, false, -1 },
  { T("쓰다듬기", "PET"),                     T("A 짧게", "A SHORT"),                             T("웃는 눈과 하트", "SMILE + HEART"),             TK_FACE, F_HAPPY, T("좋아! 헤헤", "YAY!"), false, false, false, -1 },
  { T("민아 알아봄", "KNOWN FACE"),           T("등록한 얼굴이 보일 때 (카메라, 나중 단계)", "CAMERA, LATER"), T("웃는 눈·하트", "SMILE"),        TK_FACE, F_HAPPY, T("민아 왔다! 보고 싶었어", "HI MINA!"), false, false, false, -1 },
  { T("모르는 얼굴", "STRANGER"),             T("등록 안 된 얼굴 (카메라, 나중 단계)", "CAMERA, LATER"),       T("볼이 커지고 눈을 내림", "SHY"),      TK_FACE, F_SHY, T("누, 누구세요...", "W-WHO ARE YOU?"), false, false, false, -1 },
  { T("지나가서 깸", "WAKE BY MOTION"),       T("잠자는 중 움직임 (카메라, 나중 단계)", "CAMERA, LATER"),      T("놀란 큰 눈과 !", "BIG EYES"),        TK_FACE, F_SURPRISED, T("앗! 누구 지나갔어?", "WHO WAS THAT?"), false, false, false, -1 },
  { T("QR 밥 카드", "QR FEED"),               T("A 두 번 → CHICK:FEED (나중 단계)", "QR, LATER"),             T("웃는 눈", "SMILE"),                  TK_FACE, F_HAPPY, T("냠냠! 고마워 민아", "YUM, THANKS!"), false, false, false, -1 },
  { T("QR 놀이 카드", "QR PLAY"),             T("A 두 번 → CHICK:PLAY (나중 단계)", "QR, LATER"),             T("말풍선 길이", "BUBBLE FITS"),        TK_FACE, F_CURIOUS, T("놀자! 가위바위보 할래?", "WANNA PLAY?"), false, false, false, -1 },
  { T("고양이 좋아함", "CAT"),                T("고양이 얼굴 (카메라, 나중 단계)", "CAMERA, LATER"),           T("하트 눈과 하트 2개", "HEART EYES"),   TK_FACE, F_HAPPY, T("고양이다! 너무 좋아!", "A CAT! LOVE IT!"), true, false, false, -1 },
  { T("강아지 좋아함", "DOG"),                T("강아지 얼굴 (카메라, 나중 단계)", "CAMERA, LATER"),           T("하트 눈", "HEART EYES"),              TK_FACE, F_HAPPY, T("멍멍이다! 너무 좋아!", "A DOG! LOVE IT!"), true, false, false, -1 },
  { T("나갈 준비", "LEAVE AT"),               T("B로 넘기기 (도착 화면)", "B TO ARRIVAL"),                    T("큰 시각·막대·노선 2줄", "BIG TIME"),   TK_TRIP, F_CURIOUS, "", false, false, false, -1 },
  { T("버스 곧 도착", "BUS SOON"),            T("남는 분이 ARRIVAL_SOON_MIN 보다 적을 때", "SOON"),           T("노란 화면·남은 분·주황 불", "YELLOW"), TK_ARRIVE, F_CURIOUS, "", false, false, false, -1 },
  { T("정한 시각 알람", "ALARM"),             T("ALARMS 에 적은 시각", "SET TIME"),                           T("노란 종·큰 시각·소리", "BELL"),       TK_ALARM, F_CURIOUS, "", false, false, false, -1 },
  { T("소리 설정", "SOUND"),                  T("B로 넘기기 (맨 끝 화면)", "LAST SCREEN"),                    T("A로 켜기·조용히·끄기", "A CHANGES"),   TK_SOUND, F_CURIOUS, "", false, false, false, 1 },
  { T("밤 · 잠자기", "NIGHT"),                T("23시 이후", "AFTER 23:00"),                                 T("딥그린 바탕, 감은 눈, Z", "DARK BG"),   TK_FACE, F_SLEEPY, T("쿨쿨... (소리 꺼짐)", "ZZZ..."), false, false, true, -1 },
  { T("밤에 지나가서 깸", "NIGHT WAKE"),      T("밤 잠자는 중 움직임 (카메라, 나중 단계)", "CAMERA, LATER"),   T("소리 없이 눈만 뜸", "NO SOUND"),       TK_FACE, F_SURPRISED, T("...응? (밤이라 조용히)", "HUH? (QUIET)"), false, false, true, -1 },
  { T("소리 끔", "SOUND OFF"),                T("소리 화면에서 끄기", "OFF ON SOUND SCREEN"),                 T("A를 눌러도 소리 없음", "NO SOUND"),     TK_SOUND, F_CURIOUS, "", false, false, false, 0 },
};
static const int TEST_COUNT = sizeof(TESTS) / sizeof(TESTS[0]);
static int gTestIdx = 0;
static int gTestSavedMode = -1;   // 소리 시험 화면에 들어가기 전 소리 단계 (나오면 되돌린다)

// 예시 버스 정보 (7016 버스 · 2호선)
static void testFakeTrip(int firstSec, int secondSec) {
  if (gRouteN == 0) tripSetup();
  gRouteCur = 0;
  gRoutes[0].label = T("출근길 · 신도림", "TO WORK");
  gRoutes[0].walk = 5;
  gCarN = 2;
  gCars[0] = TripCar();
  gCars[0].kind = 'B'; gCars[0].name = "7016"; gCars[0].key = "7016"; gCars[0].etaSec = firstSec;
  gCars[1] = TripCar();
  gCars[1].kind = 'T'; gCars[1].line = T("2호선", "LINE 2"); gCars[1].name = T("신도림행", "SINDORIM"); gCars[1].key = "2"; gCars[1].etaSec = secondSec;
  gTripError = "";
  gTripMissing = "";
  gTripKept = false;
  gTripMock = false;
  gTripLoading = false;
  gTripAt = gTripDataAt = millis();
  gTripRoute = 0;
}

static void testShow(int i) {
  gTestIdx = ((i % TEST_COUNT) + TEST_COUNT) % TEST_COUNT;
  const TestScreen &t = TESTS[gTestIdx];
  led(0x000000);
  k10.canvas->canvasClear();
  gFakeClockMin = 21 * 60 + 36;
  switch (t.kind) {
    case TK_FACE: {
      gFaceNight = t.night;
      if (t.night) gFakeClockMin = 23 * 60 + 40;
      fillRect(0, 0, SCR_W, SCR_H, faceBg());
      drawBars();
      Look L;
      L.face = t.face;
      L.hearts = t.hearts;
      L.closed = t.closed;
      L.caption = t.caption;
      drawFaceAll(L);
      break;
    }
    case TK_TRIP:   gFakeClockMin = 7 * 60 + 58; testFakeTrip(9 * 60 + 20, 14 * 60); arrivalDraw(); break;
    case TK_ARRIVE: gFakeClockMin = 8 * 60 + 3;  testFakeTrip(7 * 60 - 10, 14 * 60); arrivalDraw(); break;   // 걸어서 5분 + 여유 2분
    case TK_ALARM:  gFakeClockMin = 7 * 60 + 30; gAlarmIdx = -1; gAlarmStart = millis(); alarmDraw(); break;
    case TK_SOUND:
      if (t.sound >= 0) {
        if (gTestSavedMode < 0) gTestSavedMode = gSoundMode;
        gSoundMode = t.sound;
      }
      soundDraw();
      break;
  }
  if (t.kind != TK_SOUND && gTestSavedMode >= 0) { gSoundMode = gTestSavedMode; gTestSavedMode = -1; }
  // 화면 위 작은 TEST 표시
  String tag = "TEST " + String(gTestIdx + 1) + "/" + String(TEST_COUNT);
  int w = textWidth(tag, 16) + 12;
  roundRect(SCR_W - w - 2, SCR_H - 17, w, 17, 8, 0x4F46E5);
  text(tag, SCR_W - w + 4, SCR_H - 17, C_WHITE, 16);
  k10.canvas->updateCanvas();
  Serial.printf("[TEST %d/%d] %s · 실제: %s · 확인: %s\n", gTestIdx + 1, TEST_COUNT, t.name, t.when, t.check);
}

// A = 그 화면의 소리·불빛 다시
static void testReact() {
  const TestScreen &t = TESTS[gTestIdx];
  uint32_t c = t.kind == TK_ARRIVE ? C_ORANGE : t.kind == TK_ALARM ? C_YEL : t.hearts ? C_RED : C_AMBER;
  led(c);
  if (t.kind == TK_SOUND) { soundActionA(); soundDraw(); k10.canvas->updateCanvas(); }
  else if (t.kind == TK_ALARM) { alarmBeep(1047); alarmBeep(1319); }
  else if (!t.night) beep(t.kind == TK_ARRIVE ? 1568 : 1175);
  delay(400);
  led(0x000000);
  Serial.printf("[TEST %d/%d] 반응 다시 (소리 %s)\n", gTestIdx + 1, TEST_COUNT, soundModeName(gSoundMode));
}
