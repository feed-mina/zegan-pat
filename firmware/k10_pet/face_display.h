// 펫 얼굴 그리기 · 재간이 (Me 저장소 "K10 노랑 병아리 펫 재간이" 가이드 1단계)
// 작고 동그란 노랑 병아리가 화면 가운데에 앉아 있다: 둥근 몸, 머리 깃털, 날개 2개, 발 2개, 분홍 볼, 주황 부리.
// 얼굴 9개 = 표정 6개(happy curious surprised sleepy grumpy shy) + 상태 3개(listening thinking dizzy)
// 낮은 크림 바탕, 밤(NIGHT_START_HOUR~)은 딥그린 바탕.
// 화면을 통째로 지우지 않고, 바뀐 구역만 덮고 다시 그린다.
//   - 눈 띠 (깜빡임, 옆 보기): 몸 안쪽 사각형 EYE_BAND 를 몸 색으로 덮고 눈·볼·부리만
//   - 얼굴 전체 (표정이 바뀔 때, 하품, 큰 이벤트): FACE_AREA 를 바탕색으로 덮고 병아리 전체
//   - 맨 위 막대 (기분·에너지): BAR_AREA
// 화면 아래 점(화면 번호)은 건드리지 않는다.
#pragma once

// 첫 화면 캐릭터: 1 = 도트 인형 (pet_doll.h) · 0 = 노랑 병아리. config.h 에 없으면 도트 인형
#ifndef PET_DOLL
#define PET_DOLL 1
#endif

enum Face { F_HAPPY = 0, F_CURIOUS, F_SURPRISED, F_SLEEPY, F_GRUMPY, F_SHY, F_LISTENING, F_THINKING, F_DIZZY, F_COUNT };

// 얼굴 위에 덧붙는 움직임
enum Extra { EX_NONE = 0, EX_YAWN, EX_STRETCH, EX_NOD, EX_BUG, EX_TALK, EX_HUM, EX_RUN };

// 도트 인형의 온몸 동작 (그림 8장을 차례로). 병아리는 쓰지 않는다
enum Pose { POSE_NONE = 0, POSE_WAVE, POSE_JUMP, POSE_SWAY };

// 한 장면을 그리는 데 필요한 값
struct Look {
  Face face = F_CURIOUS;
  int dx = 0, dy = 0;        // 눈 위치를 옮김 (옆 보기, 꾸벅, 덜덜)
  bool closed = false;       // 깜빡여서 감은 눈
  Extra extra = EX_NONE;
  int bugX = 0, bugY = 0;    // 벌레 위치 (EX_BUG)
  const char *bubble = "";   // 혼잣말 (EX_TALK)
  int noteY = 78;            // 음표 높이 (콧노래)
  Room room = ROOM_UNKNOWN;
  bool dimmed = false;       // 눕혀서 자는 중 → 회색으로 어둡게
  bool hearts = false;       // 하트 눈 (연속 쓰다듬기, 보고 싶었어)
  const char *caption = "";
  // 아래는 도트 인형만 쓴다
  uint8_t pose = POSE_NONE, poseFrame = 0;
  int lean = 0;              // 고개 기울기 −2 ~ 2
  int ear = 0;               // 귀 쫑긋 (칸)
  int shake = 0;             // 덜덜 (점)
  bool breath = false;       // 숨 들이쉰 모양
};

// 병아리 몸 (원) 과 얼굴 자리
static const int CH_X = 120, CH_Y = 162, CH_R = 66;
static const int EYE_L = 102, EYE_R = 138, EYE_Y = 150, BEAK_Y = 168;
static const int EYE_BAND_X = 70, EYE_BAND_W = 100;     // 몸 원 안쪽에 쏙 들어가는 사각형
static const int EYE_BAND_Y = 128, EYE_BAND_H = 70;     // 128 ~ 198
#if PET_DOLL
static const int FACE_AREA_Y = 24, FACE_AREA_H = 279;   // 24 ~ 303 (점은 304 부터)
static const int BAR_AREA_H = 24;                       // 인형 귀가 24 부터라서 막대 구역을 줄였다
static const int CAM_DOT_X = SCR_W / 2 - 8, CAM_DOT_Y = 15;   // 기분 막대와 "에너지" 글자 사이
#else
static const int FACE_AREA_Y = 34, FACE_AREA_H = 262;   // 34 ~ 296 (점은 308)
static const int BAR_AREA_H = 32;
static const int CAM_DOT_X = SCR_W / 2 - 8, CAM_DOT_Y = 26;
#endif
static const uint32_t C_MOUTH_IN = 0xC8542A;
static const uint32_t C_PANEL = 0x2A2F38;

// 낮·밤 바탕. 얼굴 화면을 통째로 그릴 때(faceDraw) 정해 두고, 구역 다시 그리기는 같은 값을 쓴다.
static bool gFaceNight = false;
static uint32_t faceBg() { return gFaceNight ? C_NIGHT : C_CREAM; }
static uint32_t faceInk() { return gFaceNight ? C_CREAM : C_NIGHT; }      // 글자·손 그림
static uint32_t faceSoft() { return gFaceNight ? 0x24524A : C_LINE; }    // 빈 막대·말풍선 테두리

#if PET_DOLL
#include "pet_doll.h"
#else
// ---------------------------------------------------------------------
// 병아리 몸 (몸 원 바깥: 그림자·발·날개·깃털)
// ---------------------------------------------------------------------
static uint32_t bodyColor(const Look &L) { return L.dimmed ? 0xD8C886 : C_BODY; }

static void drawChickBody(const Look &L) {
  uint32_t body = bodyColor(L);
  int bob = (L.extra == EX_RUN && L.dy) ? -4 : 0;          // 뛰는 중 통통
  // 그림자
  fillRect(76, 229, 88, 4, gFaceNight ? 0x10302A : 0xE6DCBC);
  fillRect(88, 227, 64, 8, gFaceNight ? 0x10302A : 0xE6DCBC);
  // 발
  fillCircle(104, 226 + bob, 6, C_BEAK);
  fillCircle(136, 226 + bob, 6, C_BEAK);
  // 날개 (기지개: 위로)
  if (L.extra == EX_STRETCH) {
    fillCircle(54, 132, 12, C_CREST);
    fillCircle(186, 132, 12, C_CREST);
  } else {
    fillCircle(56, 176 + bob, 13, C_CREST);
    fillCircle(184, 176 + bob, 13, C_CREST);
  }
  // 머리 깃털
  fillCircle(116, 92 + bob, 7, C_CREST);
  fillCircle(113, 84 + bob, 5, C_CREST);
  fillCircle(127, 94 + bob, 6, C_CREST);
  fillCircle(133, 88 + bob, 4, C_CREST);
  // 몸 · 배 · 반짝임
  fillCircle(CH_X, CH_Y + bob, CH_R, body);
  fillCircle(CH_X, 204 + bob, 24, L.dimmed ? 0xCDB76A : C_BELLY);
  fillCircle(96, 116 + bob, 8, 0xFFF1C2);
  fillCircle(108, 110 + bob, 5, 0xFFF1C2);
}

// ---------------------------------------------------------------------
// 눈 · 볼 · 부리 (눈 띠 안에서만 그린다)
// ---------------------------------------------------------------------
static void drawHeart(int cx, int cy, uint32_t c, int s = 2) {   // s=2 큰 하트, s=1 작은 하트
  fillCircle(cx - 4 * s, cy - 3 * s, 5 * s, c);
  fillCircle(cx + 4 * s, cy - 3 * s, 5 * s, c);
  for (int i = 0; i < 8 * s; i++) fillRect(cx - 9 * s + i, cy - 1 * s + i, 18 * s - 2 * i, 1, c);   // 아래 뾰족한 부분
}

static void dot(int cx, int cy, int r) {        // 반짝이는 동그란 눈
  fillCircle(cx, cy, r, C_INK);
  fillCircle(cx - r / 3, cy - r / 3, r / 3 + 1, C_WHITE);
}

static void drawOneEye(const Look &L, int cx, int cy, bool right) {
  int pdx = L.dx / 4, pdy = L.dy / 4;            // 반짝임은 조금 더 따라간다
  uint32_t B = bodyColor(L);
  switch (L.face) {
    case F_HAPPY:   // ^ ^ 웃는 눈
      line(cx - 8, cy + 3, cx, cy - 5, C_INK, 3);
      line(cx, cy - 5, cx + 8, cy + 3, C_INK, 3);
      break;
    case F_CURIOUS:     // 한쪽 눈 조금 크게 (갸웃)
      if (L.room == ROOM_HUMID) {   // 축 처진 눈: 윗부분을 덮은 반쯤 감은 눈
        dot(cx, cy, 8);
        fillRect(cx - 10, cy - 10, 20, 9, B);
        line(cx - 9, cy - 1 + (right ? 2 : 0), cx + 9, cy - 1 + (right ? 0 : 2), C_INK, 2);
      } else {
        dot(cx + pdx, cy + pdy, right ? 9 : 8);
      }
      break;
    case F_SURPRISED:   // 동그란 큰 눈
      dot(cx + pdx, cy + pdy, 11);
      break;
    case F_GRUMPY:      // 뾰로통: 윗부분을 덮고 안쪽으로 내려간 눈썹
      dot(cx, cy + 2, 8);
      fillRect(cx - 10, cy - 8, 20, 7, B);
      if (right) line(cx + 10, cy - 10, cx - 8, cy - 4, C_INK, 3);
      else line(cx - 10, cy - 10, cx + 8, cy - 4, C_INK, 3);
      break;
    case F_SHY:         // 눈 피하기: 아래를 봄
      dot(cx - 2, cy + 5, 7);
      break;
    case F_LISTENING:   // 위를 봄
      dot(cx + pdx, cy - 4 + pdy, 8);
      break;
    case F_THINKING:    // 눈 굴리기 (오른쪽 위)
      dot(cx + 3, cy - 3, 8);
      break;
    case F_DIZZY:       // X X 눈
      line(cx - 7, cy - 7, cx + 7, cy + 7, C_INK, 3);
      line(cx - 7, cy + 7, cx + 7, cy - 7, C_INK, 3);
      break;
    default:            // F_SLEEPY 는 아래 감은 눈에서 처리
      break;
  }
}

static void drawEyes(const Look &L) {
  int lx = EYE_L + L.dx / 2, rx = EYE_R + L.dx / 2, y = EYE_Y + L.dy / 2;
  bool shut = L.closed || L.face == F_SLEEPY || L.extra == EX_NOD;
  if (L.extra == EX_STRETCH) {          // 기지개: 질끈 감은 > < 눈
    line(lx - 7, y - 6, lx + 5, y, C_INK, 3);
    line(lx - 7, y + 6, lx + 5, y, C_INK, 3);
    line(rx + 7, y - 6, rx - 5, y, C_INK, 3);
    line(rx + 7, y + 6, rx - 5, y, C_INK, 3);
  } else if (L.hearts && !L.closed) {   // 하트 눈
    drawHeart(lx, y + 2, C_RED, 1);
    drawHeart(rx, y + 2, C_RED, 1);
  } else if (shut) {                    // 감은 눈: ∪ 모양
    line(lx - 8, y - 1, lx, y + 4, C_INK, 3);
    line(lx, y + 4, lx + 8, y - 1, C_INK, 3);
    line(rx - 8, y - 1, rx, y + 4, C_INK, 3);
    line(rx, y + 4, rx + 8, y - 1, C_INK, 3);
  } else {
    drawOneEye(L, lx, y, false);
    drawOneEye(L, rx, y, true);
  }
}

static void drawCheeks(const Look &L) {
  bool big = L.face == F_HAPPY || L.face == F_SHY || L.hearts;
  int r = big ? 9 : 7;
  uint32_t c = L.dimmed ? 0xD9A79F : C_CHEEK;
  fillCircle(84 + L.dx / 3, 172, r, c);
  fillCircle(156 + L.dx / 3, 172, r, c);
}

// 부리 (입 대신)
static void drawMouth(const Look &L) {
  int bx = 120 + L.dx / 3;
  int by = BEAK_Y + (L.extra == EX_NOD ? L.dy / 2 : 0);
  bool open = L.extra == EX_YAWN || L.extra == EX_STRETCH || L.extra == EX_TALK ||
              L.face == F_SURPRISED || L.face == F_HAPPY;
  if (L.extra == EX_YAWN || L.extra == EX_STRETCH) {   // 하품: 크게 벌린 부리
    fillCircle(bx, by + 4, 9, C_BEAK);
    fillCircle(bx, by + 6, 5, C_MOUTH_IN);
  } else if (open) {
    fillCircle(bx, by + 2, 6, C_BEAK);
    fillCircle(bx, by + 4, 3, C_MOUTH_IN);
  } else {
    fillCircle(bx - 4, by, 4, C_BEAK);                  // 작은 부리
    fillCircle(bx + 4, by, 4, C_BEAK);
    fillRect(bx - 4, by - 4, 8, 7, C_BEAK);
  }
  if (L.face == F_DIZZY) {                             // 물결 입
    line(bx - 12, by + 12, bx - 6, by + 8, C_INK, 2);
    line(bx - 6, by + 8, bx, by + 12, C_INK, 2);
    line(bx, by + 12, bx + 6, by + 8, C_INK, 2);
    line(bx + 6, by + 8, bx + 12, by + 12, C_INK, 2);
  }
  // 더운 방: 혀 내밀고 투정
  if (L.room == ROOM_HOT && (L.face == F_CURIOUS || L.face == F_GRUMPY)) {
    fillCircle(bx + 2, by + 9, 4, C_PINK);
  }
}

static void drawFeatures(const Look &L) {
  drawCheeks(L);
  drawEyes(L);
  drawMouth(L);
}

// ---------------------------------------------------------------------
// 꾸밈 (Z, 물음표, 땀방울, 음표, 벌레, 덜덜, 별, 하트, 바람)
// ---------------------------------------------------------------------
static void drawNote(int x, int y) {
  uint32_t c = gFaceNight ? C_SAGE : 0x2FA36B;
  fillCircle(x, y, 6, c);
  fillRect(x + 4, y - 22, 3, 22, c);
  fillRect(x + 4, y - 22, 10, 4, c);
}

static void drawDecor(const Look &L) {
  uint32_t soft = gFaceNight ? 0xF5E7B0 : C_GREY;
  if (L.face == F_SLEEPY || L.extra == EX_NOD) {     // Z
    text("z", 170, 92, soft, 16);
    text("Z", 188, 64, soft, 24);
  }
  if (L.face == F_THINKING) text("?", 186, 64, faceInk(), 24);
  if (L.face == F_SURPRISED && L.extra == EX_NONE) text("!", 190, 64, C_RED, 24);
  if (L.face == F_LISTENING) {                       // 소리 듣는 표시 ((
    line(30, 120, 22, 132, soft, 3);
    line(22, 132, 30, 144, soft, 3);
    line(210, 120, 218, 132, soft, 3);
    line(218, 132, 210, 144, soft, 3);
  }
  if (L.face == F_DIZZY) {                           // 머리 위 별
    fillCircle(84, 78, 4, C_PURPLE);
    fillCircle(150, 70, 4, C_PURPLE);
    fillCircle(170, 90, 4, C_PURPLE);
  }
  if (L.hearts || (L.face == F_HAPPY && L.extra == EX_NONE && !L.dimmed)) {   // 둥실 하트
    drawHeart(186, 96, C_RED, 1);
    if (L.hearts) drawHeart(204, 74, C_RED, 1);
  }
  if (L.room == ROOM_HOT && !L.dimmed) {             // 땀방울
    fillCircle(196, 118, 6, C_BLUE);
    fillCircle(196, 111, 4, C_BLUE);
    fillCircle(196, 106, 2, C_BLUE);
  }
  if (L.room == ROOM_COLD && !L.dimmed && L.face != F_SLEEPY) {   // 덜덜 떨림 표시
    line(22, 150, 30, 160, C_BLUE, 3);
    line(22, 170, 30, 180, C_BLUE, 3);
    line(218, 150, 210, 160, C_BLUE, 3);
    line(218, 170, 210, 180, C_BLUE, 3);
  }
  bool calm = (L.face == F_HAPPY || L.face == F_CURIOUS) && !L.dimmed;
  if (L.extra == EX_HUM || (L.room == ROOM_COMFY && calm && L.extra == EX_NONE)) {   // 콧노래 음표
    drawNote(200, L.noteY + 40);
  }
  if (L.extra == EX_BUG) {                           // 날아다니는 벌레
    fillCircle(L.bugX, L.bugY, 5, C_AMBER);
    fillCircle(L.bugX - 5, L.bugY - 5, 3, soft);
    fillCircle(L.bugX + 5, L.bugY - 5, 3, soft);
  }
  if (L.extra == EX_RUN) {                           // 뛰는 중: 뒤로 날리는 바람 줄
    int s = L.dy ? 8 : 0;
    line(8 + s, 170, 36 + s, 170, soft, 3);
    line(14 + s, 186, 40 + s, 186, soft, 3);
    line(8 + s, 202, 32 + s, 202, soft, 3);
  }
}

#endif   // PET_DOLL

// ---------------------------------------------------------------------
// 맨 위 기분 · 에너지 막대
// ---------------------------------------------------------------------
static void drawBars() {
  if (gCamMark) fillCircle(CAM_DOT_X, CAM_DOT_Y, 3, gCamMark == 3 ? C_PINK : gCamMark == 2 ? C_GREEN : C_GREY);
#if SHOW_PET_BARS
  uint32_t lab = gFaceNight ? C_SAGE : C_MUTED;
  text(T("기분", "MOOD"), 6, 6, lab, 16);
  roundRect(46, 11, 60, 8, 4, faceSoft());
  if (gMoodVal > 0) roundRect(46, 11, 60 * gMoodVal / 100 < 8 ? 8 : 60 * gMoodVal / 100, 8, 4, gMoodVal >= 40 ? C_CHEEK : C_AMBER);
  text(T("에너지", "ENERGY"), 118, 6, lab, 16);
  roundRect(170, 11, 62, 8, 4, faceSoft());
  if (gEnergy > 0) roundRect(170, 11, 62 * gEnergy / 100 < 8 ? 8 : 62 * gEnergy / 100, 8, 4, gEnergy >= 20 ? C_YEL : C_AMBER);
#endif
}

// 말풍선: 재간이가 하는 말. 몸 아래에 꼬리가 위로 향한 둥근 상자 (낮 = 흰 상자, 밤 = 진한 초록 상자)
static const int BUBBLE_Y = PET_DOLL ? 258 : 250, BUBBLE_H = 40;
static void drawBubble(const char *msg, bool dimmed) {
  if (!msg || !msg[0]) return;
  String s = msg;
  int w = textWidth(s, 16) + 32;
  if (w > 224) w = 224;
  if (w < 80) w = 80;
  int x = (SCR_W - w) / 2;
  uint32_t bg = gFaceNight ? 0x24524A : C_WHITE;
  uint32_t edge = gFaceNight ? 0x2F6157 : C_LINE;
  roundRect(x - 1, BUBBLE_Y - 1, w + 2, BUBBLE_H + 2, 15, edge);   // 얇은 테두리
  roundRect(x, BUBBLE_Y, w, BUBBLE_H, 14, bg);
  for (int i = 0; i < 7; i++) fillRect(120 - i, BUBBLE_Y - 7 + i, 2 * i + 1, 1, bg);   // 위로 향한 꼬리
  textCenter(s, BUBBLE_Y + 12, dimmed ? C_GREY : (gFaceNight ? C_CREAM : C_NIGHT), 16);
}

static void drawFaceAll(const Look &L) {
#if PET_DOLL
  drawDoll(L);
#else
  drawChickBody(L);
  drawDecor(L);
  drawFeatures(L);
#endif
  drawBubble(L.extra == EX_TALK ? L.bubble : L.caption, L.dimmed);
}

// ---------------------------------------------------------------------
// 구역만 다시 그리기 (바뀐 줄만 내보내므로 빠르다)
// ---------------------------------------------------------------------
static void redrawEyes(const Look &L) {
#if PET_DOLL
  fillRect(0, DOLL_AREA_Y, SCR_W, DOLL_AREA_H, faceBg());   // 고개·숨·동작까지 바뀌어서 인형 구역을 통째로 (말풍선은 그대로)
  drawDoll(L);
#else
  fillRect(EYE_BAND_X, EYE_BAND_Y, EYE_BAND_W, EYE_BAND_H, bodyColor(L));
  fillCircle(CH_X, 204, 24, L.dimmed ? 0xCDB76A : C_BELLY);   // 배가 띠에 걸친 부분을 다시
  drawFeatures(L);
#endif
  showCanvas();
}

static void redrawFace(const Look &L) {
  fillRect(0, FACE_AREA_Y, SCR_W, FACE_AREA_H, faceBg());
  drawFaceAll(L);
  showCanvas();
}

static void redrawBars() {
  fillRect(0, 0, SCR_W, BAR_AREA_H, faceBg());
  drawBars();
  showCanvas();
}
