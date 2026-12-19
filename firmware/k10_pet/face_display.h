// 펫 얼굴 그리기 (가이드 2판 1단계)
// 얼굴 9개 = 표정 6개(happy curious surprised sleepy grumpy shy) + 상태 3개(listening thinking dizzy)
// 화면을 통째로 지우지 않고, 바뀐 구역만 바탕색으로 덮고 다시 그린다.
//   - 눈 띠 (깜빡임, 옆 보기, 덜덜): EYE_BAND
//   - 얼굴 전체 (표정이 바뀔 때, 하품, 큰 이벤트): FACE_AREA
//   - 맨 위 막대 (기분·에너지): BAR_AREA
// 화면 아래 점(화면 번호)은 건드리지 않는다.
#pragma once

enum Face { F_HAPPY = 0, F_CURIOUS, F_SURPRISED, F_SLEEPY, F_GRUMPY, F_SHY, F_LISTENING, F_THINKING, F_DIZZY, F_COUNT };

// 얼굴 위에 덧붙는 움직임
enum Extra { EX_NONE = 0, EX_YAWN, EX_STRETCH, EX_NOD, EX_BUG, EX_TALK, EX_HUM, EX_RUN };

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
};

static const int EYE_L = 75, EYE_R = 165, EYE_Y = 140, MOUTH_Y = 222;
static const int EYE_BAND_Y = 96, EYE_BAND_H = 90;      // 96 ~ 186
static const int FACE_AREA_Y = 34, FACE_AREA_H = 262;   // 34 ~ 296 (점은 308)
static const int BAR_AREA_H = 32;
static const uint32_t C_MOUTH_IN = 0x7A2E3B;
static const uint32_t C_PANEL = 0x2A2F38;

// ---------------------------------------------------------------------
// 눈 (눈 띠 안에서만 그린다)
// ---------------------------------------------------------------------
static void drawHeart(int cx, int cy, uint32_t c) {
  fillCircle(cx - 8, cy - 6, 10, c);
  fillCircle(cx + 8, cy - 6, 10, c);
  for (int i = 0; i < 16; i++) fillRect(cx - 17 + i, cy - 2 + i, 34 - 2 * i, 1, c);   // 아래 뾰족한 부분
}

static void drawOneEye(const Look &L, int cx, int cy, bool right) {
  uint32_t W = L.dimmed ? C_GREY : C_WHITE;
  int pdx = L.dx / 2, pdy = L.dy / 2;   // 눈동자는 조금 더 따라간다
  switch (L.face) {
    case F_HAPPY:   // 반달 눈
      fillCircle(cx, cy, 24, W);
      fillRect(cx - 26, cy, 52, 28, C_BG);
      break;
    case F_CURIOUS: {   // 한쪽 눈 크게 (갸웃)
      int r = right ? 27 : 20;
      fillCircle(cx, cy, r, W);
      fillCircle(cx + pdx, cy + pdy, 8, C_BG);
      if (L.room == ROOM_HUMID) {   // 축 처진 눈: 윗부분을 덮고 바깥쪽이 내려간 눈꺼풀
        fillRect(cx - 30, cy - 30, 60, 22, C_BG);
        if (right) line(cx + 26, cy - 4, cx - 22, cy - 12, W, 4);
        else line(cx - 26, cy - 4, cx + 22, cy - 12, W, 4);
      }
      break;
    }
    case F_SURPRISED:   // 동그란 큰 눈
      fillCircle(cx, cy, 30, W);
      fillCircle(cx + pdx, cy + pdy, 8, C_BG);
      break;
    case F_GRUMPY:      // 뾰로통: 윗부분을 덮고 안쪽으로 내려간 눈썹
      fillCircle(cx, cy, 20, W);
      fillRect(cx - 22, cy - 22, 44, 12, C_BG);
      if (right) line(cx + 24, cy - 28, cx - 22, cy - 16, W, 5);
      else line(cx - 24, cy - 28, cx + 22, cy - 16, W, 5);
      break;
    case F_SHY:         // 눈 피하기: 작게, 아래 옆으로
      fillCircle(cx - 8, cy + 8, 15, W);
      break;
    case F_LISTENING:   // 귀 쫑긋하고 위를 봄
      fillCircle(cx, cy, 22, W);
      fillCircle(cx + pdx, cy - 6 + pdy, 7, C_BG);
      break;
    case F_THINKING:    // 눈 굴리기 (오른쪽 위)
      fillCircle(cx, cy, 22, W);
      fillCircle(cx + 8, cy - 10, 8, C_BG);
      break;
    case F_DIZZY:       // X X 눈
      line(cx - 16, cy - 16, cx + 16, cy + 16, W, 5);
      line(cx - 16, cy + 16, cx + 16, cy - 16, W, 5);
      break;
    default:            // F_SLEEPY 는 아래 감은 눈에서 처리
      break;
  }
}

static void drawEyes(const Look &L) {
  uint32_t W = L.dimmed ? C_GREY : C_WHITE;
  int lx = EYE_L + L.dx, rx = EYE_R + L.dx, y = EYE_Y + L.dy;
  bool shut = L.closed || L.face == F_SLEEPY || L.extra == EX_NOD;
  if (L.extra == EX_STRETCH) {          // 기지개: 질끈 감은 > < 눈
    line(lx - 16, y - 10, lx + 12, y, W, 5);
    line(lx - 16, y + 10, lx + 12, y, W, 5);
    line(rx + 16, y - 10, rx - 12, y, W, 5);
    line(rx + 16, y + 10, rx - 12, y, W, 5);
  } else if (L.hearts && !L.closed) {   // 하트 눈
    drawHeart(lx, y, C_PINK);
    drawHeart(rx, y, C_PINK);
  } else if (shut) {                    // 감은 눈: 가로줄
    fillRect(lx - 23, y - 3, 46, 7, W);
    fillRect(rx - 23, y - 3, 46, 7, W);
  } else {
    drawOneEye(L, lx, y, false);
    drawOneEye(L, rx, y, true);
  }
  if (L.room == ROOM_COLD && !L.dimmed && L.face != F_SLEEPY) {   // 덜덜 떨림 표시
    line(10 + L.dx, 120, 18 + L.dx, 130, C_BLUE, 3);
    line(10 + L.dx, 140, 18 + L.dx, 150, C_BLUE, 3);
    line(230 + L.dx, 120, 222 + L.dx, 130, C_BLUE, 3);
    line(230 + L.dx, 140, 222 + L.dx, 150, C_BLUE, 3);
  }
}

// ---------------------------------------------------------------------
// 입
// ---------------------------------------------------------------------
static void drawMouth(const Look &L) {
  uint32_t W = L.dimmed ? C_GREY : C_WHITE;
  int my = MOUTH_Y + (L.extra == EX_NOD ? L.dy / 2 : 0);
  if (L.extra == EX_YAWN || L.extra == EX_STRETCH) {   // 하품: 크게 벌린 입
    fillCircle(120, my, 20, W);
    fillCircle(120, my, 15, C_MOUTH_IN);
    return;
  }
  switch (L.face) {
    case F_HAPPY:
      fillCircle(120, 212, 26, C_PINK);
      fillRect(90, 186, 60, 26, C_BG);
      break;
    case F_CURIOUS:     // 작은 o 입, 살짝 옆으로
      fillCircle(128, my, 8, W);
      fillCircle(128, my, 4, C_BG);
      break;
    case F_SURPRISED:
      fillCircle(120, 225, 16, W);
      fillCircle(120, 225, 9, C_BG);
      break;
    case F_SLEEPY:
      fillRect(105, my, 30, 5, C_GREY);
      break;
    case F_GRUMPY:      // 뾰로통 (아래로 굽은 입)
      fillCircle(120, my + 14, 18, W);
      fillCircle(120, my + 14, 13, C_BG);
      fillRect(100, my + 14, 40, 20, C_BG);
      break;
    case F_SHY:
      fillRect(110, my, 20, 4, C_PINK);
      break;
    case F_LISTENING:
      fillRect(108, my, 24, 5, W);
      break;
    case F_THINKING:    // 한쪽으로 치우친 입 ("흠")
      fillRect(122, my, 22, 5, W);
      break;
    case F_DIZZY:       // 물결 입
      line(96, my, 106, my - 6, W, 3);
      line(106, my - 6, 116, my, W, 3);
      line(116, my, 126, my - 6, W, 3);
      line(126, my - 6, 136, my, W, 3);
      line(136, my, 146, my - 6, W, 3);
      break;
    default:
      break;
  }
  // 더운 방: 혀 내밀고 투정
  if (L.room == ROOM_HOT && (L.face == F_CURIOUS || L.face == F_GRUMPY)) {
    fillCircle(126, my + 12, 8, C_PINK);
  }
}

// ---------------------------------------------------------------------
// 꾸밈 (볼, Z, 물음표, 땀방울, 음표, 벌레, 말풍선, 팔)
// ---------------------------------------------------------------------
static void drawNote(int x, int y) {
  fillCircle(x, y, 6, C_GREEN);
  fillRect(x + 4, y - 22, 3, 22, C_GREEN);
  fillRect(x + 4, y - 22, 10, 4, C_GREEN);
}

static void drawDecor(const Look &L) {
  uint32_t W = L.dimmed ? C_GREY : C_WHITE;
  if (L.face == F_HAPPY || L.face == F_SHY) {        // 발그레한 볼
    fillCircle(40, 200, 10, C_PINK);
    fillCircle(200, 200, 10, C_PINK);
  }
  if (L.face == F_SLEEPY || L.extra == EX_NOD) {     // Z
    text("z", 196, 84, C_GREY, 16);
    text("Z", 210, 60, C_GREY, 24);
  }
  if (L.face == F_THINKING) text("?", 200, 60, C_WHITE, 24);
  if (L.face == F_LISTENING) {                       // 쫑긋한 귀
    fillCircle(28, 70, 12, C_PINK);
    fillCircle(212, 70, 12, C_PINK);
  }
  if (L.face == F_DIZZY) {                           // 머리 위 별
    fillCircle(60, 76, 4, C_PURPLE);
    fillCircle(120, 62, 4, C_PURPLE);
    fillCircle(180, 76, 4, C_PURPLE);
  }
  if (L.room == ROOM_HOT && !L.dimmed) {             // 땀방울
    fillCircle(220, 78, 7, C_BLUE);
    fillCircle(220, 70, 4, C_BLUE);
    fillCircle(220, 65, 2, C_BLUE);
  }
  bool calm = (L.face == F_HAPPY || L.face == F_CURIOUS) && !L.dimmed;
  if (L.extra == EX_HUM || (L.room == ROOM_COMFY && calm && L.extra == EX_NONE)) {   // 콧노래 음표
    drawNote(200, L.noteY);
  }
  if (L.extra == EX_BUG) {                           // 날아다니는 벌레
    fillCircle(L.bugX, L.bugY, 5, C_AMBER);
    fillCircle(L.bugX - 5, L.bugY - 5, 3, C_WHITE);
    fillCircle(L.bugX + 5, L.bugY - 5, 3, C_WHITE);
  }
  if (L.extra == EX_RUN) {                           // 뛰는 중: 뒤로 날리는 바람 줄
    int s = L.dy ? 8 : 0;
    line(8 + s, 200, 40 + s, 200, C_GREY, 3);
    line(16 + s, 216, 44 + s, 216, C_GREY, 3);
    line(8 + s, 232, 36 + s, 232, C_GREY, 3);
  }
  if (L.extra == EX_STRETCH) {                       // 기지개 팔
    line(34, 250, 12, 196, W, 5);
    line(206, 250, 228, 196, W, 5);
  }
}

// ---------------------------------------------------------------------
// 맨 위 기분 · 에너지 막대
// ---------------------------------------------------------------------
static void drawBars() {
#if SHOW_PET_BARS
  text(T("기분", "MOOD"), 6, 6, C_GREY, 16);
  fillRect(46, 11, 60, 8, C_PANEL);
  fillRect(46, 11, 60 * gMoodVal / 100, 8, gMoodVal >= 40 ? C_PINK : C_AMBER);
  text(T("에너지", "ENERGY"), 118, 6, C_GREY, 16);
  fillRect(170, 11, 62, 8, C_PANEL);
  fillRect(170, 11, 62 * gEnergy / 100, 8, gEnergy >= 20 ? C_GREEN : C_AMBER);
#endif
}

// 말풍선: 펫이 하는 말. 입 아래에 꼬리가 위로 향한 둥근 상자
static const int BUBBLE_Y = 250, BUBBLE_H = 40;
static void drawBubble(const char *msg, bool dimmed) {
  if (!msg || !msg[0]) return;
  String s = msg;
  int w = textWidth(s, 16) + 24;
  if (w > 224) w = 224;
  if (w < 60) w = 60;
  int x = (SCR_W - w) / 2;
  uint32_t bg = dimmed ? 0x1E2128 : C_PANEL;
  fillRect(x + 8, BUBBLE_Y, w - 16, BUBBLE_H, bg);          // 가운데
  fillRect(x, BUBBLE_Y + 8, w, BUBBLE_H - 16, bg);
  fillCircle(x + 8, BUBBLE_Y + 8, 8, bg);                  // 둥근 모서리 4개
  fillCircle(x + w - 9, BUBBLE_Y + 8, 8, bg);
  fillCircle(x + 8, BUBBLE_Y + BUBBLE_H - 9, 8, bg);
  fillCircle(x + w - 9, BUBBLE_Y + BUBBLE_H - 9, 8, bg);
  for (int i = 0; i < 6; i++) fillRect(120 - i, BUBBLE_Y - 6 + i, 2 * i + 1, 1, bg);   // 위로 향한 꼬리
  textCenter(s, BUBBLE_Y + 12, dimmed ? C_GREY : C_WHITE, 16);
}

static void drawFaceAll(const Look &L) {
  drawDecor(L);
  drawEyes(L);
  drawMouth(L);
  drawBubble(L.extra == EX_TALK ? L.bubble : L.caption, L.dimmed);
}

// ---------------------------------------------------------------------
// 구역만 다시 그리기 (화면 전체를 지우지 않으므로 번쩍임이 적다)
// ---------------------------------------------------------------------
static void redrawEyes(const Look &L) {
  fillRect(0, EYE_BAND_Y, SCR_W, EYE_BAND_H, C_BG);
  drawEyes(L);
  k10.canvas->updateCanvas();
}

static void redrawFace(const Look &L) {
  fillRect(0, FACE_AREA_Y, SCR_W, FACE_AREA_H, C_BG);
  drawFaceAll(L);
  k10.canvas->updateCanvas();
}

static void redrawBars() {
  fillRect(0, 0, SCR_W, BAR_AREA_H, C_BG);
  drawBars();
  k10.canvas->updateCanvas();
}
