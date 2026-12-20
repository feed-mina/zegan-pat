// =====================================================================
// K10 카메라 시험 · 재간이와 따로 올리는 작은 프로그램
// 카메라가 얼굴을 알아보는지 "눈으로" 확인한다. 화면에 카메라 영상이 그대로 나온다.
//   맨 위 글자   FACE: YES / NO   ← 얼굴이 보이면 YES, 초록 불
//   A 버튼       지금 보이는 얼굴을 기억한다 (노란 불)
//   B 버튼       지금 얼굴이 누구인지 묻는다 (파란 불) → ID: 1 처럼 번호가 뜬다. 모르는 얼굴은 번호가 안 뜨거나 0 이하
//   A와 B 함께   기억한 얼굴을 모두 지운다
// 켜는 순서와 함수는 공식 예제 "AI-Face detection", "AI-Face recognition" 을 그대로 따랐다.
//   github.com/UNIHIKER/unihiker-docs docs/K10/Examples/examples_arduinoide.md
// 이 프로그램에서 얼굴이 잡히는데 재간이에서 안 잡히면 재간이 쪽 문제이고,
// 여기서도 안 잡히면 카메라·판 쪽 문제다 (공식 안내: 「Restore Device Initial Settings」로 내장 모델을 다시 넣는다).
// K10 기본 글꼴에는 한글이 없어서 화면 글자는 영어다.
// =====================================================================
#include "unihiker_k10.h"
#include "AIRecognition.h"

UNIHIKER_K10 k10;
AIRecognition ai;

volatile bool gAskLearn = false, gAskWho = false;
int gLastId = 0;
unsigned long gIdAt = 0, gLearnAt = 0, gDrawAt = 0;
bool gWiped = false;

void onA() { gAskLearn = true; }
void onB() { gAskWho = true; }

void setup() {
  Serial.begin(115200);
  k10.begin();
  k10.initScreen(2);
  ai.initAi();
  k10.initBgCamerImage();
  k10.setBgCamerImage(false);
  k10.creatCanvas();
  ai.switchAiMode(ai.NoMode);
  k10.buttonA->setPressedCallback(onA);
  k10.buttonB->setPressedCallback(onB);
  k10.setBgCamerImage(true);
  ai.switchAiMode(ai.Face);
  k10.rgb->brightness(5);
  Serial.println("[camtest] ready");
}

void loop() {
  unsigned long now = millis();

  // A와 B를 함께: 기억한 얼굴 모두 지우기
  if (k10.buttonA->isPressed() && k10.buttonB->isPressed()) {
    if (!gWiped) { gWiped = true; ai.sendFaceCmd(DELETEALL); gLastId = 0; gAskLearn = gAskWho = false; Serial.println("[camtest] delete all"); }
  } else {
    gWiped = false;
    if (gAskLearn) { gAskLearn = false; ai.sendFaceCmd(ENROLL); gLearnAt = now; Serial.println("[camtest] learn"); }
    if (gAskWho)   { gAskWho = false;   ai.sendFaceCmd(RECOGNIZE); gIdAt = 0; gLastId = 0; Serial.println("[camtest] who"); }
  }

  if (ai.isRecognized()) {
    gLastId = ai.getRecognitionID();
    gIdAt = now;
    Serial.printf("[camtest] id %d\n", gLastId);
  }

  if (now - gDrawAt < 400) { delay(20); return; }
  gDrawAt = now;

  bool face = ai.isDetectContent(AIRecognition::Face);
  int cx = face ? ai.getFaceData(AIRecognition::CenterX) : 0;
  int cy = face ? ai.getFaceData(AIRecognition::CenterY) : 0;
  int len = face ? ai.getFaceData(AIRecognition::Length) : 0;
  int wid = face ? ai.getFaceData(AIRecognition::Width) : 0;

  bool learning = gLearnAt && now - gLearnAt < 3000;
  k10.rgb->write(-1, learning ? 0xFFCC00 : face ? 0x00FF00 : 0x000000);

  k10.canvas->canvasClear();
  k10.canvas->canvasText(String("FACE: ") + (face ? "YES" : "NO "), 0, 0, face ? 0x00FF00 : 0xFF0000, k10.canvas->eCNAndENFont24, 50, true);
  if (face) {
    k10.canvas->canvasText(String("X ") + cx + "  Y " + cy, 0, 30, 0xFFFFFF, k10.canvas->eCNAndENFont16, 50, true);
    k10.canvas->canvasText(String("SIZE ") + len + " x " + wid, 0, 50, 0xFFFFFF, k10.canvas->eCNAndENFont16, 50, true);
  }
  if (learning) k10.canvas->canvasText("LEARNING... LOOK HERE", 0, 250, 0xFFCC00, k10.canvas->eCNAndENFont16, 50, true);
  else if (gIdAt && now - gIdAt < 5000) k10.canvas->canvasText(String("ID: ") + gLastId, 0, 250, 0x00CCFF, k10.canvas->eCNAndENFont24, 50, true);
  k10.canvas->canvasText("A: LEARN   B: WHO   A+B: FORGET", 0, 296, 0xFFFFFF, k10.canvas->eCNAndENFont16, 50, true);
  k10.canvas->updateCanvas();

  static bool lastFace = false;
  if (face != lastFace) { lastFace = face; Serial.printf("[camtest] face %d x=%d y=%d size=%dx%d\n", (int)face, cx, cy, len, wid); }
}
