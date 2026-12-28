// =====================================================================
// K10 AI 펫 · 본 프로그램 · 재간이
// 화면 7개 (표정 · 시계와 방 날씨 · 도착 · 녹음기 · 대화 · 유튜브 뮤직 · 카메라) + 알람 화면
// 「소리」 설정 화면은 기본으로 뺐다 (소리는 알람만. config.h USE_SOUND_SCREEN 1 로 다시 넣는다)
// 버튼 2개: B = 다음 화면 (1초 길게 = 표정 화면으로), A = 지금 화면의 일
// 표정 화면은 가이드 2판 1~4단계 (얼굴 9개·깜빡임·딴짓, 기분·에너지, 방 날씨, 자세·흔들기, 큰 이벤트)
// 재간이 가이드 1~4단계: 1 재간이 얼굴 · 2 소리 3단계와 밤 끄기 · 3 나갈 준비·버스 도착 새 디자인 · 4 알람
// 테스트 모드 (config.h TEST_MODE 1): 화면 17장을 B로 하나씩 넘겨 본다
//
// 설정은 config.h, 비밀 값은 secrets.h (secrets.example.h 를 복사해서 만든다)
// Arduino IDE 설정과 올리는 순서는 저장소의 README.md 를 본다.
// =====================================================================
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <SD.h>
#include <time.h>
#include <ArduinoJson.h>
#include "unihiker_k10.h"

#include "config.h"
#ifndef USE_SOUND_SCREEN
#define USE_SOUND_SCREEN 0   // 예전 config.h 를 그대로 쓸 때: 소리 화면 없음
#endif
#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.example.h"
#if BUILD_STEP >= 2
#error "secrets.h 가 없습니다. secrets.example.h 를 복사해 secrets.h 로 이름을 바꾸고 와이파이 값을 채우세요."
#endif
#endif

UNIHIKER_K10 k10;
Music music;
static bool gSdOk = false;   // 메모리 카드를 읽을 수 있나

// 버튼 신호 (아래 "버튼" 설명 참고). 녹음기가 "A를 눌렀나"를 물어볼 수 있게 화면 파일들보다 먼저 둔다.
static volatile bool gPressA = false, gHoldA = false, gLongA = false;
static volatile bool gShortB = false, gLongB = false;
static volatile unsigned long gADownAt = 0, gBDownAt = 0;
static volatile bool gSwallowA = false, gSwallowB = false;   // 함께 누르기로 이미 쓴 누름은 버린다

#include "pet_common.h"
#include "pet_net.h"
#include "pet_ble.h"        // 블루투스 시험 (config.h USE_BLE 1 일 때만 켜진다)
#include "pet_mood.h"        // 기분·에너지·방 날씨 (모든 화면이 같이 씀)
#include "motion_sensor.h"   // 흔들기·자세
#include "face_display.h"    // 얼굴 그리기
#include "pet_trip.h"        // 도착·나갈 시각 (zegan-alerts 서버)
#include "pet_alarm.h"       // 정한 시각 알람
#include "pet_game.h"        // 가위바위보
#include "pet_camera.h"      // 카메라 순번 (얼굴·움직임·고양이와 강아지·QR)
#include "screen1_face.h"
#include "screen2_clock.h"
#include "screen3_arrival.h"
#include "screen4_recorder.h"
#include "screen5_talk.h"
#include "screen9_interp.h"   // 실시간 통역 자막 (B 넘기기에서는 대화 바로 뒤)
#include "screen6_lyrics.h"
#include "screen7_sound.h"
#include "screen8_camera.h"   // 카메라 사진 (B 넘기기 맨 끝)
#include "pet_test.h"        // 테스트 모드

// ---------------------------------------------------------------------
// 어떤 화면을 켤지: config.h 의 BUILD_STEP 에 따라 정한다
// ---------------------------------------------------------------------
static bool gEnabled[SCR_COUNT];
static int gCur = SCR_FACE;
static bool gDirty = true;      // 다시 그려야 하나
static bool gCanSwitch = false; // B로 넘기기가 켜졌나 (3단계부터)
static unsigned long gLastButtonAt = 0;   // 마지막으로 버튼을 누르거나 화면을 옮긴 시각 (다른 화면 → 표정 화면 돌아가기용)

static void decideScreens() {
  for (int i = 0; i < SCR_COUNT; i++) gEnabled[i] = false;
  if (BUILD_STEP <= 1) { gEnabled[SCR_FACE] = true; gCur = SCR_FACE; return; }
  if (BUILD_STEP == 2) { gEnabled[SCR_CLOCK] = true; gCur = SCR_CLOCK; return; }
  gCanSwitch = true;
  gEnabled[SCR_FACE] = true;
  gEnabled[SCR_CLOCK] = true;
  gEnabled[SCR_SOUND] = USE_SOUND_SCREEN ? true : false;   // 소리 설정 화면은 기본으로 뺀다 (소리는 알람만, 2026-12-20)
  if (BUILD_STEP >= 4) gEnabled[SCR_ARRIVAL] = true;
  if (BUILD_STEP >= 5 && HAS_SD_CARD) gEnabled[SCR_RECORDER] = true;   // 카드가 없으면 건너뜀
  if (BUILD_STEP >= 6) gEnabled[SCR_TALK] = true;
  if (BUILD_STEP >= 6 && USE_INTERP && FB_USED) gEnabled[SCR_INTERP] = true;   // 자막은 그림이라 KOREAN_TEXT 1, FAST_DRAW 1 일 때만
  if (BUILD_STEP >= 7) gEnabled[SCR_LYRICS] = true;
  if (BUILD_STEP >= 5 && shotEnabled()) gEnabled[SCR_CAMERA] = true;   // 카메라 사진 화면: 카드가 있을 때, 맨 끝
  gCur = SCR_FACE;
}

static void enterScreen(int id) {
  if (gCur == SCR_CAMERA && id != SCR_CAMERA) cameraLeave();   // 연속 찍기를 멈춘다
  if (id != SCR_INTERP) interpLeave();                          // 통역을 끝내고 마이크를 놓는다
  gCur = id;
  gLastButtonAt = millis();
  led(0x000000);
  if (id != SCR_LYRICS) gMusicAuto = false;
  if (id != SCR_FACE) { gameCancel(); camPause(); }
  if (id == SCR_FACE) faceEnter();
  if (id == SCR_LYRICS) lyricsEnter();
  if (id == SCR_ARRIVAL) arrivalEnter();
  if (id == SCR_INTERP) interpEnter();
  if (id == SCR_RECORDER) recorderEnter();
  if (id == SCR_CAMERA) cameraEnter();
  gDirty = true;
  Serial.printf("[screen] %d\n", id);
}

// 알람이 끝나면 돌아갈 화면: 표정 화면, 꺼져 있으면 켜진 첫 화면
static int homeScreen() {
  if (gEnabled[SCR_FACE]) return SCR_FACE;
  for (int i = 0; i < SCR_COUNT; i++) if (gEnabled[i]) return i;
  return SCR_FACE;
}

static void nextScreen() {
  for (int k = 1; k <= SCR_COUNT; k++) {
    int id = (gCur + k) % SCR_COUNT;
    if (gEnabled[id]) { enterScreen(id); return; }
  }
}

// ---------------------------------------------------------------------
// 버튼: 눌림 신호는 짧게 기록만 하고, 실제 일은 loop 에서 한다
// ---------------------------------------------------------------------
// A: 짧게 = 지금 화면의 일 (녹음기 화면: 녹음 시작 ↔ 멈춤, 카메라 화면: 사진 한 장) · 1.2초 넘게 = 길게 (표정 화면: QR 보기, 카메라 화면: 연속 찍기) · 3초 넘게 = 아주 길게 (가사 화면: 주변 노래 듣기)
// B: 짧게 = 다음 화면 · 1초 넘게 = 표정 화면으로
// A와 B를 함께 3초 = 얼굴 등록 (표정 화면). 버튼을 뗄 때 무엇인지 정해진다.
static bool gBothFired = false;

// REC_BACKGROUND 0 일 때 녹음기가 조각 사이에 묻는다: 그사이 A를 눌렀나 (눌렀으면 그 누름은 여기서 쓴 것으로 친다)
static bool recStopWanted() {
  bool hit = gPressA || gHoldA || gLongA;
  gPressA = gHoldA = gLongA = false;
  return hit;
}

void onADown() { gADownAt = millis(); }
void onAUp() {
  if (gADownAt == 0) return;
  unsigned long held = millis() - gADownAt;
  gADownAt = 0;
  if (gSwallowA) { gSwallowA = false; return; }
  if (held >= 3000) gLongA = true; else if (held >= 1200) gHoldA = true; else gPressA = true;
}
void onBDown() { gBDownAt = millis(); }
void onBUp() {
  if (gBDownAt == 0) return;
  unsigned long held = millis() - gBDownAt;
  gBDownAt = 0;
  if (gSwallowB) { gSwallowB = false; return; }
  if (held >= 1000) gLongB = true; else gShortB = true;
}

// ---------------------------------------------------------------------
// 느린 곳 찾기: 10초마다 시리얼 모니터(115200)에 한 줄 찍는다.
//   [perf] stall 1234ms @scr 2 · draw 850ms @scr 2 · heap 45k (big 30k) · psram 3200k · rec 1 · camBg 0 · wifi 1
//   stall = 10초 동안 프로그램이 한 바퀴 도는 데 가장 오래 걸린 시간 (버튼이 이만큼 늦게 먹는다)
//   draw  = 화면을 통째로 다시 그리는 데 가장 오래 걸린 시간
//   heap  = 남은 일반 메모리 (보안 연결에는 40k 쯤 필요하다) · big = 한 번에 빌릴 수 있는 가장 큰 덩어리
//   low   = 켠 뒤 지금까지 가장 적게 남았던 때 (10초 사이에 지나간 무거운 순간도 여기 남는다)
//   ble   = 블루투스: 0 꺼짐 · 1 신호 내보내는 중 · 2 폰이 붙음
// PERF_LOG 0 이면 찍지 않는다.
// ---------------------------------------------------------------------
#ifndef PERF_LOG
#define PERF_LOG 1
#endif
static unsigned long gPerfLoopAt = 0, gPerfAt = 0, gPerfStall = 0, gPerfDraw = 0;
static int gPerfStallScr = -1, gPerfDrawScr = -1;

static void perfLoop(int scr) {
#if PERF_LOG
  unsigned long now = millis();
  if (gPerfLoopAt) {
    unsigned long gap = now - gPerfLoopAt;
    if (gap > gPerfStall) { gPerfStall = gap; gPerfStallScr = scr; }
  }
  gPerfLoopAt = now;
  if (gPerfAt == 0) gPerfAt = now;
  if (now - gPerfAt < 10000) return;
  gPerfAt = now;
  Serial.printf("[perf] stall %lums @scr %d · draw %lums @scr %d · heap %uk (big %uk, low %uk) · psram %uk · rec %d · camBg %d · wifi %d · ble %d\n",
                gPerfStall, gPerfStallScr, gPerfDraw, gPerfDrawScr,
                (unsigned)(ESP.getFreeHeap() / 1024), (unsigned)(ESP.getMaxAllocHeap() / 1024), (unsigned)(ESP.getMinFreeHeap() / 1024),
                (unsigned)(ESP.getFreePsram() / 1024),
                (int)recBusy(), (int)gCamBg, (int)(WiFi.status() == WL_CONNECTED), bleState());
  gPerfStall = gPerfDraw = 0;
  gPerfStallScr = gPerfDrawScr = -1;
#else
  (void)scr;
#endif
}

static void drawCurrent() {
  unsigned long t0 = millis();
#if FB_USED
  gFbHole = gCur == SCR_CAMERA && cameraWantsVideo();
#endif
  if (gCur == SCR_CAMERA && (cameraWantsVideo() || !fbOn())) {
    k10.canvas->canvasClear();   // 카메라 화면: 검게 칠하지 않고 투명하게만 지워서 가운데로 카메라 영상이 보이게 한다
  } else {
    if (!fbOn()) camBg(false);   // 예전 방식: 그림판을 통째로 지우는 동안 뒤의 카메라 영상이 비치지 않게 먼저 끈다
    clearScreen();
  }
  switch (gCur) {
    case SCR_FACE:     faceDraw(); break;
    case SCR_CLOCK:    clockDraw(); break;
    case SCR_ARRIVAL:  arrivalDraw(); break;
    case SCR_RECORDER: recorderDraw(); break;
    case SCR_TALK:     talkDraw(); break;
    case SCR_INTERP:   interpDraw(); break;
    case SCR_LYRICS:   lyricsDraw(); break;
    case SCR_SOUND:    soundDraw(); break;
    case SCR_CAMERA:   cameraDraw(); break;
    case SCR_ALARM:    alarmDraw(); break;
  }
  if (recBusy() && gCur != SCR_RECORDER && gCur != SCR_ALARM) fillCircle(SCR_W - 10, gCur == SCR_CAMERA ? 24 : 30, 4, C_RED);   // 다른 화면에서도 "녹음 중" 빨간 점
  bool light = (gCur == SCR_FACE && !gFaceNight) || gCur == SCR_ARRIVAL || gCur == SCR_SOUND;   // 밝은 바탕
  if (gCur != SCR_ALARM) drawDots(gEnabled, gCur, light);
  showCanvas();
  if (gCur == SCR_FACE && camWanted(millis())) camBg(true);   // 표정 화면은 다 그린 뒤에 카메라 영상을 다시 켠다 (카메라를 켜 둘 때만)
  if (gCur == SCR_CAMERA) camBg(cameraWantsVideo(), true);     // 카메라 화면은 늘 영상을 켠다 (카드가 없으면 끔)
  gDirty = false;
  static bool firstShown = false;
  if (!firstShown) { firstShown = true; Serial.printf("[boot] first screen at %lums\n", millis()); }   // 전원을 켠 뒤 첫 화면이 뜬 때
  unsigned long took = millis() - t0;
  if (took > gPerfDraw) { gPerfDraw = took; gPerfDrawScr = gCur; }
  if (took > 700) Serial.printf("[draw] screen %d took %lums\n", gCur, took);
}

// 켜자마자 재간이를 띄운다. 카메라(얼굴 찾기) 준비가 몇 초 걸릴 수 있어서, 그동안 검은 화면 대신 재간이가 보이게 한다.
// 공식 예제 순서대로 그림판은 카메라 준비 뒤에 만들어야 해서, 여기서는 그림판 없이 밑그림을 사진처럼 바로 붙인다.
// 카메라 일꾼이 생기기 전에 붙이고, 카메라 영상을 꺼 둔 동안(그림판에 첫 화면을 그린 직후)에 떼어 내야 서로 부딪치지 않는다.
#if FB_USED && !TEST_MODE
static lv_obj_t *gSplash = nullptr;
static lv_img_dsc_t gSplashImg;
static void splashShow() {
  fbBegin();
  if (!fbOn() || gCur != SCR_FACE) return;
  fillRect(0, 0, SCR_W, SCR_H, faceBg());
  drawBars();
  drawFaceAll(Look());
  drawDots(gEnabled, gCur, true);
  gSplashImg.header.always_zero = 0;
  gSplashImg.header.w = SCR_W;
  gSplashImg.header.h = SCR_H;
  gSplashImg.header.cf = LV_IMG_CF_TRUE_COLOR;
  gSplashImg.data_size = SCR_W * SCR_H * sizeof(lv_color_t);
  gSplashImg.data = (const uint8_t *)gFb;
  gSplash = lv_img_create(lv_scr_act());
  lv_img_set_src(gSplash, &gSplashImg);
  lv_obj_set_pos(gSplash, 0, 0);
  lv_task_handler();
  Serial.printf("[boot] chick shown at %lums\n", millis());
}
static void splashHide() {
  if (gSplash) lv_obj_del(gSplash);
  gSplash = nullptr;
}
#else
static void splashShow() { fbBegin(); }
static void splashHide() {}
#endif

void setup() {
  Serial.begin(115200);
  unsigned long bootT0 = millis();
  k10.begin();
  k10.initScreen(2);           // 세로 방향 (가로 240 × 세로 320)
  unsigned long bootScreen = millis();
  decideScreens();
  splashShow();
  unsigned long bootSplash = millis();
#if !TEST_MODE
  camSetupBeforeCanvas();      // 공식 예제 순서: 카메라 준비는 그림판을 만들기 전에
#endif
  unsigned long bootCam = millis();
  k10.creatCanvas();
  k10.setScreenBackground(C_BG);
  k10.rgb->brightness(5);
  led(0x000000);
  randomSeed(esp_random());     // ESP32 칩의 무작위 숫자

  alarmSetup();
#if TEST_MODE
  // 테스트 모드: 카메라·와이파이 없이 화면만 넘겨 본다
  k10.buttonA->setPressedCallback(onADown);
  k10.buttonA->setUnPressedCallback(onAUp);
  k10.buttonB->setPressedCallback(onBDown);
  k10.buttonB->setUnPressedCallback(onBUp);
  tripSetup();
  Serial.printf("[TEST] 테스트 모드: 화면 %d장. B = 다음, A = 반응 다시, B 1초 = 처음\n", TEST_COUNT);
  testShow(0);
  return;
#endif
  // 첫 화면을 카드·카메라 켜기보다 먼저 그린다. 끝에서 enterScreen 이 한 번 더 부르지만 같은 그림이라 눈에 띄지 않는다.
  enterScreen(gCur);
  drawCurrent();
  splashHide();
  faceSetup();
  unsigned long bootFace = millis();

#if HAS_SD_CARD
  k10.initSDFile();
  gSdOk = SD.begin(21) || SD.begin();   // 다른 K10 예제들이 쓰는 방법. 21번은 카드 칸 선택 핀으로 쓰인다.
  Serial.println(gSdOk ? "[sd] ok" : "[sd] failed");
#endif
  // 켜는 데 어디서 시간이 걸렸나 (1000 = 1초). 첫 화면이 실제로 뜬 때는 바로 뒤의 "[boot] first screen" 줄.
  Serial.printf("[boot] screen %lums · chick %lums · camera %lums · canvas+face %lums · card %lums\n",
                bootScreen - bootT0, bootSplash - bootScreen, bootCam - bootSplash, bootFace - bootCam, millis() - bootFace);

  // 와이파이는 기다리지 않는다. 연결을 시작만 하고 바로 첫 화면을 그린다 (붙으면 wifiTick 이 시각을 맞춘다).
  // 전에는 여기서 "와이파이 연결 중..." 을 띄우고 길게는 15초를 기다려서, 재간이가 늦게 나왔다 (2026-12-20).
  if (BUILD_STEP >= 2) wifiStart();
  bleSetup();   // USE_BLE 0 이면 아무것도 안 한다

  k10.buttonA->setPressedCallback(onADown);
  k10.buttonA->setUnPressedCallback(onAUp);   // A 도 뗄 때를 알아야 짧게·길게·3초를 가른다
  // B 는 화면 넘기기(3단계부터)와 가위바위보의 "보"에 쓴다
  k10.buttonB->setPressedCallback(onBDown);
  k10.buttonB->setUnPressedCallback(onBUp);
  tripSetup();
  enterScreen(gCur);
}

void loop() {
#if TEST_MODE
  if (gLongB) { gLongB = false; gShortB = false; testShow(0); }
  if (gShortB) { gShortB = false; testShow(gTestIdx + 1); }
  if (gPressA || gHoldA || gLongA) { gPressA = gHoldA = gLongA = false; testReact(); }
  delay(20);
  return;
#endif
  perfLoop(gCur);
  // 0) 알람 화면의 버튼: A = 끄기, B = 몇 분 뒤 다시, B 1초 = 끄기
  if (gCur == SCR_ALARM && (gPressA || gHoldA || gLongA || gShortB || gLongB)) {
    bool snooze = gShortB && !(gPressA || gHoldA || gLongA);
    gPressA = gHoldA = gLongA = gShortB = gLongB = false;
    if (snooze) alarmSnooze(); else alarmOff();
    enterScreen(homeScreen());
    if (gCur == SCR_FACE) startReaction(F_HAPPY, 2500, snooze ? T("조금만 더 자자...", "5 MORE MIN...") : T("알람 껐어! 좋은 하루", "ALARM OFF!"), C_YEL);
  }

  // 1) 버튼 처리
  // A와 B를 함께 3초 (표정 화면) = 얼굴 등록
  if (gADownAt && gBDownAt) {
    unsigned long now = millis();
    if (!gBothFired && gCur == SCR_FACE && now - gADownAt >= 3000 && now - gBDownAt >= 3000) {
      gBothFired = true;
      gSwallowA = gSwallowB = true;
      gLastButtonAt = now;
      faceEnroll();
    }
  } else {
    gBothFired = false;
  }
  if (gLongB) {
    gLongB = false; gShortB = false;
    if (gCur == SCR_LYRICS && !lyricsBusy()) musicLeftByButton();
    if (!(gCur == SCR_LYRICS && lyricsBusy())) enterScreen(SCR_FACE);
  }
  if (gShortB) {
    gShortB = false;
    gLastButtonAt = millis();
    if (gCur == SCR_FACE && gameWantsB()) faceActionB();   // 게임 중 B = 보
    else if (gCur == SCR_LYRICS && lyricsWantsB()) { lyricsActionB(); gDirty = true; }   // 가사 넘겨 보기 중 B = 위로
    else if (gCur == SCR_LYRICS && lyricsBusy()) { }        // 듣는 중에는 그대로
    else if (gCur == SCR_INTERP && interpWantsB()) { interpActionB(); gDirty = true; }   // 말 고르기 목록 닫기
    else if (gCanSwitch) {
      if (gCur == SCR_LYRICS) musicLeftByButton();
      nextScreen();
    }
  }
  // A 길게: 표정 화면 = QR 보기, 가사 화면에서 3초 넘게 = 주변 노래 듣기. 다른 화면에서는 짧게와 같다
  if (gHoldA || gLongA) {
    bool very = gLongA;
    gHoldA = gLongA = false;
    if (gCur == SCR_FACE) { faceHoldA(); gLastButtonAt = millis(); }
    else if (gCur == SCR_LYRICS && very) { lyricsActionHoldA(); gDirty = true; gLastButtonAt = millis(); }
    else if (gCur == SCR_CAMERA) { cameraHoldA(); gDirty = true; gLastButtonAt = millis(); }   // 카메라 화면: 연속 찍기 시작·멈춤
    else if (gCur == SCR_INTERP) { interpHoldA(); gDirty = true; gLastButtonAt = millis(); }   // 통역 화면: 상대 말 고르기
    else gPressA = true;
  }
  if (gPressA) {
    gPressA = false;
    switch (gCur) {
      case SCR_FACE:     faceActionA(); break;
      case SCR_CLOCK:    clockActionA(); break;
      case SCR_ARRIVAL:  arrivalActionA(); break;
      case SCR_RECORDER: recorderActionA(); break;
      case SCR_TALK:     talkActionA(); break;
      case SCR_INTERP:   interpActionA(); break;
      case SCR_LYRICS:
        if (gCanSwitch && lyricsAtEnd()) { musicLeftByButton(); nextScreen(); }   // 가사 마지막 쪽에서 A = 다음 화면
        else lyricsActionA();
        break;
      case SCR_SOUND:    soundActionA(); break;
      case SCR_CAMERA:   cameraActionA(); break;
    }
    if (gCur != SCR_FACE) gDirty = true;   // 표정 화면은 바뀐 구역만 스스로 다시 그린다
    gLastButtonAt = millis();              // 녹음·대화처럼 오래 걸리는 일은 끝난 때부터 센다
  }
  // 버튼을 눌러서 쓰는 화면(녹음·대화·소리·카메라)에서 HOME_AFTER_SEC 초 동안 버튼이 없으면 표정 화면으로 돌아간다.
  // 켜 두고 보는 화면(시계·도착·가사)은 그대로 머문다. 알람 화면은 따로 5분 규칙이 있다.
  // 대화 화면이 듣고·생각하고·말하는 중이면 끝날 때까지 기다린다.
  if (HOME_AFTER_SEC > 0 && gCanSwitch && gEnabled[SCR_FACE] && (gCur == SCR_RECORDER || gCur == SCR_TALK || gCur == SCR_INTERP || gCur == SCR_SOUND || gCur == SCR_CAMERA)) {
    bool busy = (gCur == SCR_TALK && gTalk != TALK_IDLE && gTalk != TALK_ERROR) || (gCur == SCR_INTERP && interpBusy()) || (gCur == SCR_RECORDER && recBusy()) || (gCur == SCR_CAMERA && shotBusy());
    if (busy) gLastButtonAt = millis();
    else if (millis() - gLastButtonAt >= (unsigned long)HOME_AFTER_SEC * 1000UL) enterScreen(SCR_FACE);
  }
  // 버튼을 누른 직후에는 먼저 그려서 반응을 바로 보여 준다
  if (gDirty) { drawCurrent(); delay(10); return; }

  // 2) 펫의 기분·에너지·방 날씨, 도착 알림 시간대는 어느 화면에 있든 계속 돈다
  petBackgroundTick();
  if (recorderBackgroundTick() && gCur != SCR_FACE) gDirty = true;   // 녹음 불빛 · 끝난 녹음 정리
  alarmBackgroundTick();
  if (alarmTakePending()) { enterScreen(SCR_ALARM); drawCurrent(); }
  tripBackgroundTick(gCur == SCR_ARRIVAL);
  if (gCur != SCR_ALARM && tripTakeLeaveAlert()) {
    // 나갈 때다: 어느 화면에 있든 표정 화면으로 와서 펫이 뛰며 알린다
    if (gCur != SCR_FACE) enterScreen(SCR_FACE);
    faceLeaveAlert(gLeaveAlertLabel);
    if (!gDirty) faceTick();
  }

  // 폰에서 노래를 틀면 가사 화면으로, 노래가 한참 멈추면 표정 화면으로
  if (gEnabled[SCR_LYRICS]) {
    int go = musicWatch(gCur == SCR_FACE, gCur == SCR_LYRICS, !gameActive() && gEvent != EX_RUN);
    if (go) {
      gMusicOpening = go > 0;
      enterScreen(go > 0 ? SCR_LYRICS : SCR_FACE);
      drawCurrent();
    }
  }

  // 3) 화면마다 할 일 (센서 읽기, 시간 지나기, 새로 받기)
  bool changed = false;
  switch (gCur) {
    case SCR_FACE:     changed = faceTick(); break;
    case SCR_CLOCK:    changed = clockTick(); break;
    case SCR_ARRIVAL:  changed = arrivalTick(); break;
    case SCR_RECORDER: changed = recorderTick(); break;
    case SCR_TALK:     changed = talkTick(); break;
    case SCR_INTERP:   changed = interpTick(); break;
    case SCR_LYRICS:   changed = lyricsTick(); break;
    case SCR_SOUND:    changed = soundTick(); break;
    case SCR_CAMERA:   changed = cameraTick(); break;
    case SCR_ALARM: {
      bool redraw = false;
      if (alarmTick(redraw)) enterScreen(homeScreen());   // 5분 동안 안 누르면 표정 화면으로
      changed = redraw;
      break;
    }
  }
  if (changed) drawCurrent();

  // 와이파이: 붙은 순간 시각 맞추기, 끊겼으면 30초마다 다시 붙어 보기
  if (BUILD_STEP >= 2) wifiTick();
  bleTick(gCur);
  delay(20);
}
