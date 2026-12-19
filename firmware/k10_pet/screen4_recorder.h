// 화면 4 · 녹음기 (만드는 순서 5번, 메모리 카드가 있을 때만)
// A = 녹음. K10 공식 녹음 기능은 "몇 초 녹음해서 카드에 저장"만 있어서,
// A를 한 번 누르면 RECORD_SECONDS 초 동안 녹음하고 저절로 멈춘다. 녹음 중에는 빨간 불.
#pragma once

static int gRecCount = -1;          // 카드에 있는 녹음 파일 수
static bool gRecording = false;
static String gRecLast = "";

// 카드에서 rec_001.wav, rec_002.wav ... 중 비어 있는 다음 번호를 찾는다
static int recNextNumber() {
  int n = 1;
  char path[24];
  while (n < 1000) {
    snprintf(path, sizeof(path), "/rec_%03d.wav", n);
    if (!SD.exists(path)) break;
    n++;
  }
  return n;
}

static void recorderEnter() {
  if (gSdOk) gRecCount = recNextNumber() - 1;
}

static void recorderDraw() {
  drawTag("RECORDER");
  if (!gSdOk) {
    textCenter("NO MEMORY CARD", 120, C_AMBER, 24);
    textCenter("INSERT CARD AND RESET", 170, C_GREY, 16);
    return;
  }
  if (gRecording) {
    fillCircle(120, 110, 26, C_RED);
    textCenter("RECORDING " + String(RECORD_SECONDS) + "s", 170, C_WHITE, 24);
    textCenter("PLEASE WAIT", 210, C_GREY, 16);
    return;
  }
  textCenter("A: RECORD " + String(RECORD_SECONDS) + "s", 110, C_WHITE, 24);
  textCenter("SAVED FILES: " + String(max(0, gRecCount)), 160, C_GREY, 16);
  if (gRecLast.length()) textCenter("LAST: " + gRecLast, 190, C_GREEN, 16);
}

static bool recorderTick() { return false; }

// A = 녹음 시작 (정해진 초가 지나면 저절로 멈춤)
static void recorderActionA() {
  if (!gSdOk) return;
  int n = recNextNumber();
  char k10path[28], name[20];
  snprintf(name, sizeof(name), "rec_%03d.wav", n);
  snprintf(k10path, sizeof(k10path), "S:/%s", name);

  gRecording = true;
  clearScreen(); recorderDraw(); k10.canvas->updateCanvas();
  led(C_RED);
  music.recordSaveToTFCard(k10path, RECORD_SECONDS);   // 이 줄이 끝날 때까지 녹음한다
  led(0x000000);
  gRecording = false;
  gRecLast = name;
  gRecCount = n;
}
