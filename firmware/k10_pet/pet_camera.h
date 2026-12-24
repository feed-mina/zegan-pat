// 카메라 놀이 (재간이 가이드: 카메라 아이디어 5가지)
//   1 얼굴 따라보기 · 2 등록한 얼굴 반기기 · 3 지나가면 깨기 · 4 QR 카드 명령 · 5 고양이·강아지 보면 좋아하기
// K10 카메라는 한 번에 한 가지만 찾는다 (얼굴 / 고양이·강아지 / 움직임 / QR). 그래서 순번을 돌린다:
//   자는 중 = 움직임 · 깨어 있음 = 얼굴 · CAT_CHECK_EVERY_S 초마다 CAT_CHECK_FOR_S 초 고양이·강아지 · A 길게 = QR 5초
// 여기서는 "무엇이 보였나"만 알아내고, 펫의 반응은 screen1_face.h 가 한다.
// 공식 함수: github.com/UNIHIKER/unihiker-docs docs/K10/CodeReference (AIRecognition).
// 켜는 순서는 공식 얼굴 예제와 똑같이 맞췄다 (docs/K10/Examples "AI-Face detection"):
//   화면 준비 → initAi → initBgCamerImage → setBgCamerImage(false) → 그림판 만들기 → NoMode → setBgCamerImage(true) → Face
// 처음에는 그림판을 먼저 만들고 카메라 영상을 끈 채로 두었는데, 그 상태에서는 실물에서 얼굴을 못 알아봤다 (2026-12-20).
#pragma once

// 카메라 사진 화면 (screen8_camera.h). config.h 에 없으면 끈 것으로 본다.
#ifndef USE_CAMERA_SHOT
#define USE_CAMERA_SHOT 0
#endif
// 카메라 영상을 쓰나: 얼굴 놀이가 켜졌거나, 카메라 사진 화면이 켜지고 카드가 있을 때
#define CAM_IMAGE_USED (USE_CAMERA_FACE || (USE_CAMERA_SHOT && HAS_SD_CARD))

#if USE_CAMERA_FACE
#include "AIRecognition.h"
AIRecognition ai;
#endif

// 카메라가 주는 그림의 크기. K10 은 세로로 선 240x320 이다 (공식 카메라 라이브러리의 크기표에서 확인, 2026-12-24).
// 전에는 config.h 의 CAM_FRAME_W 320 · CAM_FRAME_H 240 을 써서, 얼굴이 가운데 있어도 옆을 봤다. 옛 config.h 에 남아 있어도 이제 쓰지 않는다.
static const int CAM_PIC_W = 240, CAM_PIC_H = 320;

enum CamMode { CAM_OFF = 0, CAM_MOVE, CAM_FACE, CAM_CAT, CAM_QR };

// 한 번 살펴본 결과
struct CamSeen {
  bool moved = false;      // 움직임이 보임 (자는 중)
  bool face = false;       // 얼굴이 보임
  int lookX = 0, lookY = 0;   // 얼굴이 있는 쪽 (눈을 옮길 점 수, −12 ~ 12)
  int faceId = 0;          // 얼굴 알아보기가 끝났을 때: 1 이상 = 등록한 얼굴 번호, −1 = 모르는 얼굴, 0 = 아직 모름
  bool pet = false;        // 고양이·강아지가 보임
  String qr = "";          // 읽은 QR 글자
};

// 카메라를 켜 두는 시간(초). 표정 화면에 들어올 때와 잠에서 깰 때 이만큼만 켠다 (2026-12-20 민아님 결정).
//   켜진 동안: 얼굴 따라보기 · 등록한 얼굴 반기기 · 마지막 CAT_CHECK_FOR_S 초는 고양이·강아지 찾기
//   QR 보기(A 길게)와 얼굴 등록(A+B 3초)은 누르면 그때 켜진다.
//   0 = 예전처럼 표정 화면에 있는 동안 계속 켠다 (자는 동안 "지나가면 깨기"도 이때만 된다).
//   바꾸려면 config.h 에 #define CAM_WINDOW_SEC 30 처럼 한 줄 넣는다.
#ifndef CAM_WINDOW_SEC
#define CAM_WINDOW_SEC 20
#endif

static CamMode gCam = CAM_OFF;
static unsigned long gCamUntil = 0;   // 이때까지 카메라를 켜 둔다 (CAM_WINDOW_SEC 가 0 이 아닐 때)
static bool gCamReady = false;
static bool gCamBg = false;   // 카메라 영상이 지금 화면 뒤에 켜져 있나
static bool gCamImgReady = false;   // 카메라 영상(화면 뒤 배경)을 준비했나 (얼굴 놀이나 카메라 사진 화면이 켜져 있을 때)
static unsigned long gCamPollAt = 0, gCamModeAt = 0;
static unsigned long gQrUntil = 0;            // 이때까지 QR 을 본다
static unsigned long gRecogAskAt = 0;         // 마지막으로 "이 얼굴 누구야" 물은 시각
static bool gRecogWaiting = false;
static unsigned long gEnrollUntil = 0;        // 얼굴 등록 중

static const unsigned long CAM_POLL_MS = 200;
static const unsigned long CAM_SETTLE_MS = 400;   // 모드를 바꾼 뒤 이만큼은 결과를 믿지 않는다
static const unsigned long RECOG_EVERY_MS = 3000;

static void camSet(CamMode m) {
#if USE_CAMERA_FACE
  if (!gCamReady || m == gCam) return;
  gCam = m;
  gCamModeAt = millis();
  gRecogWaiting = false;
  switch (m) {
    case CAM_MOVE: ai.switchAiMode(ai.Move); ai.setMotinoThreshold(MOTION_LEVEL); break;
    case CAM_FACE: ai.switchAiMode(ai.Face); break;
    case CAM_CAT:  ai.switchAiMode(ai.Cat); break;
    case CAM_QR:   ai.switchAiMode(ai.Code); break;
    default:       ai.switchAiMode(ai.NoMode); break;
  }
  Serial.printf("[cam] mode %d\n", (int)m);
#else
  (void)m;
#endif
}

// 켤 때 두 번에 나눠 부른다. 공식 예제 순서: 그림판(creatCanvas)을 만들기 "전"에 카메라를 준비한다.
static void camSetupBeforeCanvas() {
#if USE_CAMERA_FACE
  ai.initAi();
#endif
#if CAM_IMAGE_USED
  k10.initBgCamerImage();
  k10.setBgCamerImage(false);
  gCamImgReady = true;
#endif
}

// 그림판을 만든 "뒤": 공식 예제는 여기서 카메라 영상을 켠 다음 얼굴 찾기로 바꾼다.
// 펫은 화면 전체를 색으로 덮어 그리므로 카메라 영상은 그 아래에 가려진다 (가려지는지는 실물 확인 전. 영상이 보이면 CAM_BG_ON 0).
static void camSetupAfterCanvas() {
#if USE_CAMERA_FACE
  ai.switchAiMode(ai.NoMode);
  k10.setBgCamerImage(CAM_BG_ON ? true : false);
  gCamBg = CAM_BG_ON ? true : false;
  gCamReady = true;
  camSet(CAM_FACE);
  Serial.printf("[cam] ready (bg %d)\n", (int)CAM_BG_ON);
#endif
}

// 카메라 영상(화면 뒤 배경)을 켜거나 끈다.
// 펫 그림판을 통째로 지우는 순간(clearScreen)에는 그림판이 잠깐 투명해져서 뒤의 카메라 영상이 비친다.
// 그래서 표정 화면에서만 켜 두고, 다른 화면에 있을 때와 화면 전체를 다시 그리는 동안에는 끈다 (2026-12-20 기기 시험 영상).
// video = true: 카메라 사진 화면(화면 8)처럼 영상을 보여 주려고 켤 때. 이때는 CAM_BG_ON 과 상관없이 켠다.
static void camBg(bool on, bool video = false) {
#if CAM_IMAGE_USED
  if (!gCamImgReady) return;
  on = on && (CAM_BG_ON || video);
  if (on == gCamBg) return;
  gCamBg = on;
  k10.setBgCamerImage(on);
  Serial.printf("[cam] bg %d\n", (int)on);
#else
  (void)on; (void)video;
#endif
}

// 다른 화면으로 갈 때: 카메라를 쉬게 하고 영상도 끈다
static void camPause() { camSet(CAM_OFF); camBg(false); gQrUntil = 0; gCamUntil = 0; }

// 표정 화면에 들어올 때·잠에서 깰 때: CAM_WINDOW_SEC 초 동안 카메라를 켠다
static void camWake(unsigned long now) {
  if (CAM_WINDOW_SEC > 0) gCamUntil = now + (unsigned long)CAM_WINDOW_SEC * 1000UL;
}

// 지금 카메라가 켜져 있어야 하나
static bool camWanted(unsigned long now) {
  if (!gCamReady) return false;
  if (CAM_WINDOW_SEC == 0) return true;
  if (gQrUntil && now < gQrUntil) return true;
  if (gEnrollUntil && now < gEnrollUntil) return true;
  return gCamUntil && now < gCamUntil;
}

// A 길게: QR 카드를 QR_WINDOW_S 초 동안 본다
static bool camStartQr(unsigned long now) {
  if (!gCamReady) return false;
  gQrUntil = now + (unsigned long)QR_WINDOW_S * 1000UL;
  camSet(CAM_QR);
  return true;
}

// A와 B를 함께 3초: 지금 보이는 얼굴을 등록한다 (1번 얼굴 = 주인)
static bool camEnroll(unsigned long now) {
#if USE_CAMERA_FACE
  if (!gCamReady) return false;
  gQrUntil = 0;
  camSet(CAM_FACE);
  ai.sendFaceCmd(ENROLL);
  gEnrollUntil = now + 4000;
  Serial.println("[cam] enroll");
  return true;
#else
  (void)now;
  return false;
#endif
}

static int camLookFrom(int v, int full, bool flip) {
  if (full <= 0) return 0;
  int d = (v - full / 2) * 12 / (full / 2);
  if (d > 12) d = 12;
  if (d < -12) d = -12;
  return flip ? -d : d;
}

// CAM_POLL_MS 마다 카메라를 살핀다. 살폈으면 true 와 함께 seen 을 채운다.
// asleep: 펫이 자는 중인가 · wantGreet: 지금 얼굴이 누구인지 물어봐도 되나 (인사한 지 오래됨)
static bool camPoll(bool asleep, bool wantGreet, unsigned long now, CamSeen &seen) {
  seen = CamSeen();
#if USE_CAMERA_FACE
  if (!gCamReady || now - gCamPollAt < CAM_POLL_MS) return false;
  gCamPollAt = now;
  if (gQrUntil && now >= gQrUntil) gQrUntil = 0;

  // 켜 둘 때가 아니면 찾기와 영상을 모두 끈다
  if (!camWanted(now)) {
    if (gCam != CAM_OFF) { camSet(CAM_OFF); camBg(false); }
    gCamUntil = 0;
    return false;
  }
  camBg(true);   // 영상을 먼저 켜고 찾기를 고른다 (공식 예제 순서)

  // 순번 정하기
  bool catSlot = CAM_WINDOW_SEC > 0
                   ? (CAT_CHECK_EVERY_S > 0 && gCamUntil && now + (unsigned long)CAT_CHECK_FOR_S * 1000UL >= gCamUntil)   // 켜 둔 시간의 끝 몇 초
                   : (CAT_CHECK_EVERY_S > 0 && (now / 1000) % CAT_CHECK_EVERY_S < CAT_CHECK_FOR_S);
  if (gQrUntil) camSet(CAM_QR);
  else if (gEnrollUntil && now < gEnrollUntil) camSet(CAM_FACE);
  else if (asleep) camSet(CAM_MOVE);
  else if (catSlot) camSet(CAM_CAT);
  else camSet(CAM_FACE);
  if (gEnrollUntil && now >= gEnrollUntil) gEnrollUntil = 0;
  if (now - gCamModeAt < CAM_SETTLE_MS) return true;

  switch (gCam) {
    case CAM_MOVE:
      seen.moved = ai.isDetectContent(AIRecognition::Move);
      break;
    case CAM_FACE:
      seen.face = ai.isDetectContent(AIRecognition::Face);
      if (seen.face) {
        seen.lookX = camLookFrom(ai.getFaceData(AIRecognition::CenterX), CAM_PIC_W, CAM_MIRROR);
        seen.lookY = camLookFrom(ai.getFaceData(AIRecognition::CenterY), CAM_PIC_H, false) / 2;
        if (gEnrollUntil) break;
        if (gRecogWaiting && ai.isRecognized()) {
          int id = ai.getRecognitionID();
          seen.faceId = id > 0 ? id : -1;
          gRecogWaiting = false;
          Serial.printf("[cam] face id %d\n", id);
        } else if (wantGreet && !gRecogWaiting && now - gRecogAskAt >= RECOG_EVERY_MS) {
          gRecogAskAt = now;
          gRecogWaiting = true;
          ai.sendFaceCmd(RECOGNIZE);
        } else if (gRecogWaiting && now - gRecogAskAt >= 2500) {
          seen.faceId = -1;                 // 대답이 없으면 모르는 얼굴로 본다
          gRecogWaiting = false;
        }
      } else {
        gRecogWaiting = false;
      }
      break;
    case CAM_CAT:
      seen.pet = ai.isDetectContent(AIRecognition::Cat);
      break;
    case CAM_QR:
      if (ai.isDetectContent(AIRecognition::Code)) {
        seen.qr = ai.getQrCodeContent();
        seen.qr.trim();
      }
      break;
    default:
      break;
  }
  return true;
#else
  (void)asleep; (void)wantGreet; (void)now;
  return false;
#endif
}
