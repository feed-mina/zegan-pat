// 미니게임 · 가위바위보 (가이드 2판 6단계). 표정 화면 안에서 돈다.
//   기분 70 넘고 에너지 40 넘으면 펫이 먼저 "LET'S PLAY?" → 10초 안에 A = 시작, B = 다음에
//   내는 법: A = 가위 · B = 보 · 흔들기 = 바위. 한 판에 3초 안에 낸다 (늦으면 그 판은 펫 승)
//   3판 2선승 (비기면 다시). 한 게임에 에너지 −5
//   내가 이기면 펫 기분 +10, 펫이 분해하며 "ONE MORE!" · 지면 펫이 으쓱, 기분 +2
// 게임 중에만 B가 "보"가 된다. 끝나면 원래대로.
#pragma once

enum GameState { G_OFF = 0, G_ASK, G_THROW, G_REVEAL, G_END };
enum Hand { HAND_NONE = -1, HAND_ROCK = 0, HAND_PAPER, HAND_SCISSORS };

static GameState gGame = G_OFF;
static unsigned long gGameAt = 0;
static int gRound = 1, gMeWins = 0, gPetWins = 0;
static Hand gMyHand = HAND_NONE, gPetHand = HAND_NONE;
static int gRoundResult = 0;          // 1 = 내가 이김, -1 = 펫이 이김, 0 = 비김
static bool gGameDirty = false;
static unsigned long gGameBarAt = 0;

static const unsigned long ASK_MS = 10000, THROW_MS = 3000, REVEAL_MS = 1800, END_MS = 3000;

#if FAST_TEST
static const unsigned long PLAY_ASK_MS = 1 * MIN_MS;
#else
static const unsigned long PLAY_ASK_MS = PLAY_ASK_MIN * MIN_MS;
#endif
static unsigned long gNextPlayAskAt = 0;

static bool gameActive() { return gGame != G_OFF; }
static bool gameWantsB() { return gGame == G_ASK || gGame == G_THROW; }

// 이긴 쪽: 1 = a, -1 = b, 0 = 비김
static int handBeats(Hand a, Hand b) {
  if (a == HAND_NONE) return -1;
  if (a == b) return 0;
  if ((a == HAND_ROCK && b == HAND_SCISSORS) || (a == HAND_SCISSORS && b == HAND_PAPER) || (a == HAND_PAPER && b == HAND_ROCK)) return 1;
  return -1;
}

static const char *handName(Hand h) {
  switch (h) {
    case HAND_ROCK:     return T("바위", "ROCK");
    case HAND_PAPER:    return T("보", "PAPER");
    case HAND_SCISSORS: return T("가위", "SCISSORS");
    default:            return T("늦었어!", "TOO LATE");
  }
}

// 손 그림 (가운데 x, y)
static void drawHand(Hand h, int x, int y, uint32_t c) {
  switch (h) {
    case HAND_ROCK:
      fillCircle(x, y, 24, c);
      line(x - 12, y - 6, x + 12, y - 6, faceBg(), 2);
      line(x - 12, y + 4, x + 12, y + 4, faceBg(), 2);
      break;
    case HAND_PAPER:
      fillRect(x - 20, y - 10, 40, 34, c);
      for (int i = 0; i < 4; i++) fillRect(x - 20 + i * 11, y - 30, 8, 22, c);
      break;
    case HAND_SCISSORS:
      line(x - 4, y + 4, x - 18, y - 28, c, 6);
      line(x + 4, y + 4, x + 18, y - 28, c, 6);
      fillCircle(x - 8, y + 14, 10, c);
      fillCircle(x + 8, y + 14, 10, c);
      break;
    default:
      text("?", x - 6, y - 12, c, 24);
      break;
  }
}

static void gameDraw() {
  fillRect(0, FACE_AREA_Y, SCR_W, FACE_AREA_H, faceBg());
  unsigned long now = millis();
  if (gGame == G_ASK) {
    // 웃는 얼굴 + 말풍선
    Look L; L.face = F_HAPPY; L.extra = EX_TALK; L.bubble = T("놀자! A 좋아 · B 다음에", "PLAY? A YES / B LATER");
    drawFaceAll(L);
    unsigned long left = now - gGameAt < ASK_MS ? ASK_MS - (now - gGameAt) : 0;
    fillRect(20, PET_DOLL ? 300 : 293, 200 * left / ASK_MS, 3, C_PINK);
  } else {
    textCenter(T(String(gRound) + "번째 판", "ROUND " + String(gRound)), 40, C_GREY, 16);
    textCenter(T("나 ", "YOU ") + String(gMeWins) + " : " + String(gPetWins) + T(" 펫", " PET"), 62, faceInk(), 24);
    textCenterAt(T("나", "YOU"), 60, 100, C_GREY);
    textCenterAt(T("펫", "PET"), 180, 100, C_GREY);
    if (gGame == G_THROW) {
      drawHand(HAND_NONE, 60, 160, faceInk());
      drawHand(HAND_NONE, 180, 160, faceInk());
      textCenter(T("A 가위   B 보", "A SCISSORS  B PAPER"), 220, faceInk(), 16);
      textCenter(T("흔들면 바위", "SHAKE = ROCK"), 242, faceInk(), 16);
      unsigned long left = now - gGameAt < THROW_MS ? THROW_MS - (now - gGameAt) : 0;
      fillRect(20, 270, 200 * left / THROW_MS, 6, left < 1000 ? C_ORANGE : C_GREEN);
    } else {
      drawHand(gMyHand, 60, 160, faceInk());
      drawHand(gPetHand, 180, 160, C_PINK);
      textCenterAt(handName(gMyHand), 60, 200, C_GREY);
      textCenterAt(handName(gPetHand), 180, 200, C_GREY);
      if (gGame == G_REVEAL) {
        const char *res = gRoundResult > 0 ? T("네가 이겼어!", "YOU WIN!") : gRoundResult < 0 ? T("내가 이겼지!", "PET WINS!") : T("비겼다, 한 번 더", "DRAW, AGAIN");
        textCenter(res, 236, gRoundResult > 0 ? C_GREEN : gRoundResult < 0 ? C_PINK : C_AMBER, 24);
      } else {   // G_END
        bool iWon = gMeWins > gPetWins;
        textCenter(iWon ? T("분해! 한 판 더!", "ONE MORE!") : T("헤헤, 내가 이겼다", "HEHE, I WIN"), 236, iWon ? C_AMBER : C_PINK, 24);
      }
    }
  }
  showCanvas();
}

static void gameStartRound() {
  gGame = G_THROW;
  gGameAt = millis();
  gMyHand = HAND_NONE;
  gPetHand = HAND_NONE;
  gGameDirty = true;
}

// 펫이 먼저 "놀자!" 할지 본다. 하면 true
static bool gameMaybeAsk(unsigned long now, bool calm) {
  if (gGame != G_OFF || !calm || isNight()) return false;
  if (gNextPlayAskAt == 0) gNextPlayAskAt = now + PLAY_ASK_MS;
  if (now < gNextPlayAskAt) return false;
  if (gMoodVal <= 70 || gEnergy <= 40) return false;
  gNextPlayAskAt = now + PLAY_ASK_MS;
  gGame = G_ASK;
  gGameAt = now;
  gGameDirty = true;
  led(C_PINK);
  beep(988);
  Serial.println("[game] ask");
  return true;
}

static void gameBegin() {
  gRound = 1; gMeWins = 0; gPetWins = 0;
  changeEnergy(-5);
  led(C_GREEN);
  gameStartRound();
  Serial.println("[game] start");
}

static void gameCancel() {
  if (gGame == G_OFF) return;
  gGame = G_OFF;
  led(0x000000);
}

static void gameThrow(Hand h) {
  if (gGame != G_THROW || gMyHand != HAND_NONE) return;
  gMyHand = h;
  gPetHand = (Hand)random(0, 3);
  gRoundResult = handBeats(gMyHand, gPetHand);
  gGame = G_REVEAL;
  gGameAt = millis();
  gGameDirty = true;
  beep(gRoundResult > 0 ? 1047 : gRoundResult < 0 ? 523 : 784);
}

// 버튼: A (가위, 또는 "놀자" 수락)
static void gameOnA() {
  if (gGame == G_ASK) gameBegin();
  else if (gGame == G_THROW) gameThrow(HAND_SCISSORS);
}

// 버튼: B (보, 또는 "다음에")
static void gameOnB() {
  if (gGame == G_ASK) { gameCancel(); return; }
  if (gGame == G_THROW) gameThrow(HAND_PAPER);
}

// 게임이 끝나서 표정 화면으로 돌아가야 하면 true
static bool gameTick(unsigned long now) {
  if (gGame == G_OFF) return false;

  // 흔들기 = 바위
  ShakeKind shake;
  bool postureChanged;
  if (motionPoll(shake, postureChanged) && gGame == G_THROW && gShakePower >= GAME_ROCK_G) gameThrow(HAND_ROCK);

  unsigned long t = now - gGameAt;
  switch (gGame) {
    case G_ASK:
      if (t >= ASK_MS) { gameCancel(); return true; }
      if (now - gGameBarAt >= 500) { gGameBarAt = now; gGameDirty = true; }
      break;
    case G_THROW:
      if (t >= THROW_MS) {                 // 늦음 → 그 판은 펫 승
        gMyHand = HAND_NONE;
        gPetHand = (Hand)random(0, 3);
        gRoundResult = -1;
        gGame = G_REVEAL;
        gGameAt = now;
        gGameDirty = true;
        beep(523);
      } else if (now - gGameBarAt >= 200) { gGameBarAt = now; gGameDirty = true; }
      break;
    case G_REVEAL:
      if (t >= REVEAL_MS) {
        if (gRoundResult > 0) gMeWins++;
        else if (gRoundResult < 0) gPetWins++;
        if (gMeWins >= 2 || gPetWins >= 2) {
          gGame = G_END;
          gGameAt = now;
          gGameDirty = true;
          if (gMeWins > gPetWins) { changeMood(+10); led(C_AMBER); }   // 분해하지만 놀아 줘서 기분은 좋다
          else { changeMood(+2); led(C_PINK); }
        } else {
          if (gRoundResult != 0) gRound++;
          gameStartRound();
        }
      }
      break;
    case G_END:
      if (t >= END_MS) {
        gGame = G_OFF;
        led(0x000000);
        Serial.printf("[game] end %d:%d\n", gMeWins, gPetWins);
        return true;
      }
      break;
    default:
      break;
  }
  if (gGameDirty) { gGameDirty = false; gameDraw(); }
  return false;
}
