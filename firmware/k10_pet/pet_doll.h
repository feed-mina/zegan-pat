// 도트 인형 재간이 (2026-12-24 민아님 결정: 3D 인형을 게임 도트로, 움직임은 "고개 갸웃" + "알아보고 인사")
//   몸 = 미리 만든 그림 (doll_sprites.h, 29장 약 60KB). 눈·입·볼과 하트·땀·음표 = 여기서 그때그때 그린다.
//   그래서 메모리 카드가 없어도 되고, 표정마다 그림을 새로 만들지 않아도 된다.
//   눈은 얼굴에 붙어 있다. 옆을 볼 때는 눈을 밀지 않고 고개가 기운 그림(DOLL_LEAN 5장)으로 바꾼다.
// face_display.h 가 PET_DOLL 1 일 때만 부른다.
#pragma once
#include "doll_sprites.h"

static const int DOLL_Z = 3;                                   // 도트 한 칸 = 화면 3점
static const int DOLL_X = (240 - DOLL_W * DOLL_Z) / 2, DOLL_Y = 24;
static const int DOLL_AREA_Y = 24, DOLL_AREA_H = 226;          // 24 ~ 250. 말풍선 꼬리(251)는 안 건드린다

// 도트 부품. 글자 하나 = 한 칸, '0' = 비움, '/' = 다음 줄
static const char *const DP_EYE    = "0KK0/KWKK/KWKK/KKKK/0KK0";
static const char *const DP_BIG    = "0KKK0/KWWKK/KWWKK/KKKKK/KKKWK/0KKK0";
static const char *const DP_HALF   = "KWKK/KKKK/0KK0";
static const char *const DP_SMILE  = "0KK0/K00K";
static const char *const DP_SHUT   = "K00K/0KK0";
static const char *const DP_BLINK  = "KKKK";
static const char *const DP_CROSS  = "K00K/0KK0/0KK0/K00K";
static const char *const DP_LOVE   = "0R0R0/RRRRR/RRRRR/0RRR0/00R00";
static const char *const DP_CHEEK  = "0PPP/PPPP/0PPp";
static const char *const DP_BLUSH  = "0PPP0/PPPPP/PPPPp/0PPp0";
static const char *const DM_CAT    = "K00K00K/0KK0KK0";
static const char *const DM_OPEN   = "KKKKKK/KMMMMK/KMTTMK/0KKKK0";
static const char *const DM_ROUND  = "0KK0/KMMK/KMMK/0KK0";
static const char *const DM_YAWN   = "0KKKK0/KMMMMK/KMMMMK/KMTTMK/0KKKK0";
static const char *const DM_FLAT   = "KKKK";
static const char *const DM_SAD    = "0KKK0/K000K";
static const char *const DF_HEART  = "0R0R0/RRRRR/0RRR0/00R00";
static const char *const DF_DROP   = "0U0/UUU/UUU/0U0";
static const char *const DF_Z      = "ggg/00g/0g0/ggg";
static const char *const DF_MARK   = "R/R/R/0/R";
static const char *const DF_STAR   = "0Y0/YYY/0Y0";
static const char *const DF_NOTE   = "00N/00N/NNN/NN0";
static const char *const DF_ASK    = "III0/000I/0II0/0000/0I00";

static uint32_t dollInk(char k) {
  switch (k) {
    case 'K': return DOLL_PAL[13];
    case 'W': return 0xFFFFFF;
    case 'M': return DOLL_PAL[14];
    case 'T': return DOLL_PAL[15];
    case 'P': return DOLL_PAL[9];
    case 'p': return DOLL_PAL[10];
    case 'R': return DOLL_PAL[11];
    case 'U': return 0x58B7FF;
    case 'Y': return 0xFFC21A;
    case 'g': return gFaceNight ? 0xF5E7B0 : C_GREY;
    case 'N': return gFaceNight ? C_SAGE : 0x2FA36B;
    default:  return faceInk();
  }
}
static uint32_t dollShade(uint32_t c, bool dimmed) {           // 눕혀서 자는 중이면 조금 어둡게
  if (!dimmed) return c;
  return ((((c >> 16) & 255) * 4 / 5) << 16) | ((((c >> 8) & 255) * 4 / 5) << 8) | ((c & 255) * 4 / 5);
}

// 부품 하나를 화면 점 자리(px, py)에 그린다. s = 한 칸의 크기(점). 같은 색이 이어지면 한 번에 칠한다
static void dollPart(const char *p, int px, int py, int s, bool dimmed = false) {
  int x = 0, y = 0;
  while (*p) {
    if (*p == '/') { p++; x = 0; y++; continue; }
    int n = 1;
    while (p[n] == *p) n++;
    if (*p != '0') fillRect(px + x * s, py + y * s, n * s, s, dollShade(dollInk(*p), dimmed));
    x += n;
    p += n;
  }
}
static int partWidth(const char *p) { int n = 0; while (p[n] && p[n] != '/') n++; return n; }

// 몸 그림 한 장. breath = 숨 쉬느라 몸통 한 줄을 접고 위쪽을 한 칸 내린다 · ear = 귀만 옆으로 (칸)
static void dollBody(int idx, int ox, int oy, bool breath, int ear, bool dimmed) {
  const int CUT = 57, EAR_ROWS = 13;
  const uint8_t *pix = DOLL_PIX[idx];
  for (int y = 0; y < DOLL_H; y++) {
    if (breath && y == CUT) continue;
    int yy = oy + (y + (breath && y < CUT ? 1 : 0)) * DOLL_Z;
    int shift = y < EAR_ROWS ? ear : 0;
    for (int x = 0; x < DOLL_W;) {
      uint8_t b = pix[(y * DOLL_W + x) / 2], k = (x & 1) ? (b & 15) : (b >> 4);
      int n = 1;
      while (x + n < DOLL_W) {
        uint8_t b2 = pix[(y * DOLL_W + x + n) / 2], k2 = ((x + n) & 1) ? (b2 & 15) : (b2 >> 4);
        if (k2 != k) break;
        n++;
      }
      if (k) fillRect(ox + (x + shift) * DOLL_Z, yy, n * DOLL_Z, DOLL_Z, dollShade(DOLL_PAL[k], dimmed));
      x += n;
    }
  }
}

static int dollPoseFirst(uint8_t pose) { return pose == POSE_WAVE ? DOLL_WAVE : pose == POSE_JUMP ? DOLL_JUMP : DOLL_SWAY; }

// 어느 그림을 쓸까
static int dollIndex(const Look &L) {
  if (L.extra == EX_STRETCH) return DOLL_JUMP + 1;                        // 두 팔 번쩍
  if (L.extra == EX_RUN) return DOLL_JUMP + (L.dy ? 3 : 6);               // 폴짝폴짝
  if (L.pose != POSE_NONE) return dollPoseFirst(L.pose) + L.poseFrame % 8;
  int lean = L.lean;
  if (L.face == F_LISTENING || L.face == F_SHY) lean = -1;                // 귀를 기울이는 · 수줍은 모습
  if (L.face == F_THINKING) lean = 2;
  return DOLL_LEAN + 2 + (lean < -2 ? -2 : lean > 2 ? 2 : lean);
}

static void dollFeatures(const Look &L, int idx, int ox, int oy, bool breath) {
  float cx = DOLL_FACE[idx][0] / 100.0f, cy = DOLL_FACE[idx][1] / 100.0f + (breath ? 1 : 0), tilt = DOLL_FACE[idx][2] / 100.0f;
  auto put = [&](const char *p, float u, int v) {
    dollPart(p, ox + (int)lroundf(cx + u - (partWidth(p) - 1) / 2.0f) * DOLL_Z, oy + (int)lroundf(cy + v + u * tilt) * DOLL_Z, DOLL_Z, L.dimmed);
  };
  const char *cheek = (L.face == F_SHY || L.hearts) ? DP_BLUSH : DP_CHEEK;
  put(cheek, -9.4f, -1);
  put(cheek, 9.4f, -1);

  // 눈
  const char *eye = DP_EYE;
  int v = -7;
  bool brow = false;
  if (L.extra == EX_STRETCH || L.extra == EX_YAWN)          { eye = DP_SHUT; v = -5; }
  else if (L.closed)                                        { eye = DP_BLINK; v = -4; }
  else if (L.hearts)                                        { eye = DP_LOVE; }
  else if (L.face == F_SLEEPY || L.extra == EX_NOD)         { eye = DP_SHUT; v = -5; }
  else if (L.face == F_SURPRISED)                           { eye = DP_BIG; v = -8; }
  else if (L.face == F_HAPPY)                               { eye = DP_SMILE; v = -5; }
  else if (L.face == F_GRUMPY)                              { eye = DP_HALF; v = -5; brow = true; }
  else if (L.face == F_DIZZY)                               { eye = DP_CROSS; v = -6; }
  else if (L.face == F_SHY)                                 { v = -6; }
  else if (L.face == F_CURIOUS && L.room == ROOM_HUMID)     { eye = DP_HALF; v = -5; }   // 끈적해서 축 처진 눈
  put(eye, -5.6f, v);
  put(eye, 5.6f, v);
  if (brow) {                                               // 안쪽으로 내려간 눈썹
    put(DP_BLINK, -6.6f, -7);
    put(DP_BLINK, 6.6f, -7);
    put("K", -3, -6);
    put("K", 3, -6);
  }
  put("KK", 0, -2);                                         // 코

  // 입
  const char *mouth = DM_CAT;
  if (L.extra == EX_YAWN || L.extra == EX_STRETCH) mouth = DM_YAWN;
  else if (L.pose == POSE_WAVE || L.pose == POSE_JUMP || L.extra == EX_TALK || L.hearts) mouth = DM_OPEN;
  else if (L.face == F_SURPRISED || L.face == F_DIZZY || L.face == F_LISTENING) mouth = DM_ROUND;
  else if (L.face == F_SLEEPY || L.face == F_THINKING || L.face == F_SHY || L.extra == EX_NOD) mouth = DM_FLAT;
  else if (L.face == F_GRUMPY) mouth = DM_SAD;
  else if (L.room == ROOM_COLD) mouth = DM_SAD;
  else if (L.room == ROOM_HOT) mouth = DM_ROUND;
  else if (L.face == F_HAPPY) mouth = DM_OPEN;
  put(mouth, 0, 0);
}

// 하트 · 땀 · 음표 · Z · 별 … 몸을 가리지 않게 양옆 빈 곳에 둔다
static void dollDecor(const Look &L) {
  uint32_t soft = gFaceNight ? 0xF5E7B0 : C_GREY;
  int k = L.poseFrame % 4;                                  // 동작 중에는 하트가 조금씩 떠오른다
  if (L.face == F_SLEEPY || L.extra == EX_NOD) { dollPart(DF_Z, 182, 48, 3); dollPart(DF_Z, 198, 30, 4); }
  if (L.face == F_THINKING) dollPart(DF_ASK, 204, 40, 5);
  if (L.face == F_SURPRISED && L.extra == EX_NONE) dollPart(DF_MARK, 200, 36, 6);
  if (L.face == F_DIZZY) { dollPart(DF_STAR, 38, 40, 5); dollPart(DF_STAR, 192, 34, 5); dollPart(DF_STAR, 26, 74, 4); }
  if (L.hearts || (L.face == F_HAPPY && L.extra == EX_NONE && !L.dimmed)) {
    dollPart(DF_HEART, 200, 44 - k * 3, 6);
    if (L.hearts) dollPart(DF_HEART, 10, 74 - k * 3, 6);
  }
  if (L.face == F_LISTENING) {                              // 소리 듣는 표시 ((
    line(30, 120, 22, 132, soft, 3); line(22, 132, 30, 144, soft, 3);
    line(210, 130, 218, 142, soft, 3); line(218, 142, 210, 154, soft, 3);
  }
  if (L.room == ROOM_HOT && !L.dimmed) dollPart(DF_DROP, 24, 84, 5);
  if (L.room == ROOM_COLD && !L.dimmed && L.face != F_SLEEPY) {   // 덜덜
    line(16, 150, 24, 160, C_BLUE, 3); line(16, 170, 24, 180, C_BLUE, 3);
    line(224, 150, 216, 160, C_BLUE, 3); line(224, 170, 216, 180, C_BLUE, 3);
  }
  bool calm = (L.face == F_HAPPY || L.face == F_CURIOUS) && !L.dimmed;
  if (L.extra == EX_HUM || (L.room == ROOM_COMFY && calm && L.extra == EX_NONE && L.pose == POSE_NONE)) dollPart(DF_NOTE, 208, L.noteY + 36, 5);
  if (L.extra == EX_BUG) {
    fillCircle(L.bugX, L.bugY, 5, C_AMBER);
    fillCircle(L.bugX - 5, L.bugY - 5, 3, soft);
    fillCircle(L.bugX + 5, L.bugY - 5, 3, soft);
  }
  if (L.extra == EX_RUN) {                                  // 뒤로 날리는 바람 줄
    int s = L.dy ? 8 : 0;
    line(4 + s, 170, 26 + s, 170, soft, 3);
    line(8 + s, 186, 30 + s, 186, soft, 3);
    line(4 + s, 202, 24 + s, 202, soft, 3);
  }
}

// 인형 전체 (그림자 → 몸 → 얼굴 → 꾸밈)
static void drawDoll(const Look &L) {
  int idx = dollIndex(L);
  int ox = DOLL_X + L.shake, oy = DOLL_Y + (L.extra == EX_NOD && L.dy ? DOLL_Z : 0);
  bool breath = L.breath && L.pose == POSE_NONE && L.extra == EX_NONE;
  bool air = (L.pose == POSE_JUMP && L.poseFrame % 8 >= 1 && L.poseFrame % 8 <= 4) || (L.extra == EX_RUN && L.dy);
  uint32_t ground = gFaceNight ? 0x10302A : 0xD9D2BE;
  int half = air ? 33 : 45;                                 // 떠 있으면 그림자가 작다
  fillRect(120 - half, DOLL_Y + (DOLL_H - 3) * DOLL_Z, half * 2, 6, ground);
  fillRect(120 - half + 9, DOLL_Y + (DOLL_H - 1) * DOLL_Z, half * 2 - 18, 3, ground);
  dollBody(idx, ox, oy, breath, L.pose == POSE_NONE ? L.ear : 0, L.dimmed);
  dollFeatures(L, idx, ox, oy, breath);
  dollDecor(L);
}
