// 화면 8 · 카메라 (B 넘기기 맨 끝 화면, 메모리 카드가 있을 때만)
// 이 화면에 있을 때만 카메라 영상이 화면에 보이고, 다른 화면으로 가면 카메라를 끈다.
//   A 짧게 = 사진 한 장 (/photos/0001.bmp …)
//   A 길게 (1.2초 넘게 눌렀다 떼기) = 연속 찍기 시작. SHOT_EVERY_SEC 초마다 한 장씩 (/burst001/0001.bmp …)
//   연속 찍는 중에 A (짧게든 길게든) = 멈추기 · B = 멈추고 다음 화면
//
// K10 은 동영상 파일을 스스로 만들지 못한다. 그래서 연속 사진을 카드에 모으고,
// 컴퓨터에서 이어 붙여 짧은 영상으로 만든다 (README "사진을 영상으로 잇기").
//
// 사진 저장은 K10 공식 함수 k10.photoSaveToTFCard("S:/폴더/이름.bmp") 하나로 한다 (BMP 그림 파일).
//   주소 앞 "S:" 는 K10 함수용, 카드 안을 살필 때(SD.exists 등)는 "S:" 를 뺀 "/폴더/이름.bmp" 를 쓴다 (녹음기와 같은 방식).
//   남의 K10 사진기 예제에 "한 장 찍는 데 3초쯤" 이라고 적혀 있다. 그래서 연속 찍기 간격은 실제로 그보다 짧아지지 않는다 (실물 확인 전).
// 녹음기도 같은 카드를 쓰므로, 녹음하는 동안에는 찍지 않는다 (한꺼번에 카드에 쓰면 둘 다 망가질 수 있어서).
#pragma once

static bool gShotBurst = false;            // 연속 찍는 중
static int gShotBurstDir = 0;              // 지금 연속 찍기 폴더 번호 (burst001 → 1)
static int gShotBurstCount = 0;            // 이번 연속 찍기에서 찍은 장수
static unsigned long gShotNextAt = 0;      // 다음 장을 찍을 시각
static int gShotSingleCount = -1;          // /photos 에 있는 사진 수 (-1 = 아직 안 셈)
static int gShotBurstDirs = -1;            // 카드에 있는 burst 폴더 수 (-1 = 아직 안 셈)
static int gShotFailRow = 0;               // 연달아 실패한 수
static uint32_t gShotLastSize = 0;         // 마지막 사진 파일 크기 (남은 장수 어림용)
static String gShotMsg = "";               // 잠깐 보여 줄 한 줄
static uint32_t gShotMsgColor = 0xFFFFFF;
static unsigned long gShotMsgUntil = 0;
static bool gShotSaving = false;           // 지금 저장 중 (화면에 "찰칵")

static bool shotEnabled() { return USE_CAMERA_SHOT && HAS_SD_CARD; }
static bool shotBusy() { return gShotBurst; }

static void shotSay(const String &s, uint32_t color, unsigned long ms = 2500) {
  gShotMsg = s;
  gShotMsgColor = color;
  gShotMsgUntil = millis() + ms;
}

// 1 부터 차례로 붙인 이름 중 비어 있는 첫 번호를 찾는다. 하나씩 다 묻지 않고 반씩 좁혀서 찾는다 (사진이 수백 장이어도 빠르게).
// fmt 는 "/photos/%04d.bmp" 처럼 번호 자리가 하나인 모양
static int shotFirstFree(const char *fmt, int maxN) {
  char p[32];
  int lo = 0, hi = 1;   // lo = 있는 것이 확실한 번호 (0 = 아무것도 없음), hi = 살펴볼 번호
  while (hi <= maxN) {
    snprintf(p, sizeof(p), fmt, hi);
    if (!SD.exists(p)) break;
    lo = hi;
    hi *= 2;
  }
  if (hi > maxN) hi = maxN + 1;
  while (hi - lo > 1) {   // lo 는 있음, hi 는 없음
    int mid = (lo + hi) / 2;
    snprintf(p, sizeof(p), fmt, mid);
    if (SD.exists(p)) lo = mid; else hi = mid;
  }
  return lo + 1;
}

static void shotCountFiles() {
  if (!gSdOk) return;
  if (gShotSingleCount < 0) gShotSingleCount = shotFirstFree("/photos/%04d.bmp", 9999) - 1;
  if (gShotBurstDirs < 0) gShotBurstDirs = shotFirstFree("/burst%03d", 999) - 1;
}

// 카드에 남은 자리 (MB). 모르면 -1
static long shotFreeMb() {
  if (!gSdOk) return -1;
  uint64_t total = SD.totalBytes(), used = SD.usedBytes();
  if (total == 0 || used > total) return -1;
  return (long)((total - used) / (1024ULL * 1024ULL));
}

// 한 장 찍어 저장한다. dir = "/photos" 또는 "/burst001", n = 파일 번호. 성공하면 true
static bool shotSave(const char *dir, int n) {
  char sdPath[40], k10Path[44];
  snprintf(sdPath, sizeof(sdPath), "%s/%04d.bmp", dir, n);
  snprintf(k10Path, sizeof(k10Path), "S:%s", sdPath);
  if (!SD.exists(dir)) SD.mkdir(dir);
  if (SHOT_FLASH) led(0xFFFFFF);
  unsigned long t0 = millis();
  k10.photoSaveToTFCard(k10Path);   // 이 줄이 끝날 때까지 기다린다 (남의 예제: 3초쯤)
  unsigned long took = millis() - t0;
  if (SHOT_FLASH) led(0x000000);
  bool ok = false;
  if (SD.exists(sdPath)) {
    File f = SD.open(sdPath);
    if (f) {
      gShotLastSize = f.size();
      ok = gShotLastSize > 0;
      f.close();
    }
  }
  Serial.printf("[shot] %s %s %lums %luB\n", ok ? "saved" : "FAILED", sdPath, took, (unsigned long)gShotLastSize);
  if (ok) gShotFailRow = 0; else gShotFailRow++;
  return ok;
}

// "찰칵" 을 먼저 그려 보여 준 뒤 저장한다 (저장하는 동안은 화면이 멈춰 있으므로)
static void shotShowSaving() {
  gShotSaving = true;
  fillRect(0, SCR_H - 76, SCR_W, 76, C_BG);
  textCenter(T("찰칵! 저장 중...", "SNAP! SAVING..."), SCR_H - 60, C_YEL, 24);
  showCanvas();
}

// 방금 찍은 사진을 재간이 집(server/)의 사진첩에 올린다. 올렸으면 true. 못 올려도 사진은 카드에 남아 있다.
#ifndef PHOTO_UPLOAD
#define PHOTO_UPLOAD 1
#endif
static bool shotUpload(const char *sdPath) {
  if (!gWifiOk) return false;
  gShotSaving = true;
  fillRect(0, SCR_H - 76, SCR_W, 76, C_BG);
  textCenter(T("사진첩에 올리는 중...", "UPLOADING..."), SCR_H - 56, C_YEL, 16);
  showCanvas();
  netWaitAsk();
  WiFiClientSecure safe;
  HTTPClient http;
  int code = homeSendFile(http, safe, "/photo", sdPath, "image/bmp");
  http.end();
  Serial.printf("[shot] upload %d\n", code);
  return code == 200;
}

static bool shotBlockedByRec() {
  if (!recBusy()) return false;
  shotSay(T("녹음 중이라 못 찍어요", "RECORDING - CAN'T SHOOT"), C_AMBER);
  return true;
}

static void shotSingle() {
  if (!gSdOk) return;
  if (shotBlockedByRec()) return;
  shotCountFiles();
  int n = gShotSingleCount + 1;
  if (n > 9999) { shotSay(T("사진이 너무 많아요", "TOO MANY PHOTOS"), C_AMBER); return; }
  shotShowSaving();
  if (shotSave("/photos", n)) {
    gShotSingleCount = n;
    beep(1568);   // 한 장 찍을 때만 "삑" (연속 찍기는 조용히)
    char name[24];
    snprintf(name, sizeof(name), "/photos/%04d.bmp", n);
    if (PHOTO_UPLOAD && homeSet()) {
      bool up = shotUpload(name);
      shotSay(up ? T("사진첩에 올렸어요!", "IN THE ALBUM!") : T("카드에만 저장했어요", "SAVED ON CARD ONLY"), up ? C_GREEN : C_AMBER);
    } else {
      shotSay(String(T("저장했어요 ", "SAVED ")) + (name + 1), C_GREEN);
    }
  } else {
    shotSay(T("저장하지 못했어요", "SAVE FAILED"), C_AMBER);
  }
  gShotSaving = false;
}

static void shotBurstStop(const char *why) {
  if (!gShotBurst) return;
  gShotBurst = false;
  Serial.printf("[shot] burst %03d stop (%s) %d shots\n", gShotBurstDir, why, gShotBurstCount);
  char s[48];
  snprintf(s, sizeof(s), "burst%03d · ", gShotBurstDir);
  shotSay(String(s) + String(gShotBurstCount) + T("장 저장", " SHOTS"), gShotBurstCount > 0 ? C_GREEN : C_AMBER, 4000);
}

static void shotBurstStart() {
  if (!gSdOk || gShotBurst) return;
  if (shotBlockedByRec()) return;
  shotCountFiles();
  int d = gShotBurstDirs + 1;
  if (d > 999) { shotSay(T("연속 폴더가 너무 많아요", "TOO MANY FOLDERS"), C_AMBER); return; }
  char dir[16];
  snprintf(dir, sizeof(dir), "/burst%03d", d);
  if (!SD.mkdir(dir) && !SD.exists(dir)) { shotSay(T("폴더를 못 만들었어요", "MKDIR FAILED"), C_AMBER); return; }
  gShotBurstDirs = d;
  gShotBurstDir = d;
  gShotBurstCount = 0;
  gShotFailRow = 0;
  gShotBurst = true;
  gShotNextAt = millis();   // 바로 첫 장
  Serial.printf("[shot] burst %03d start\n", d);
}

// ---------------------------------------------------------------------
// 화면 (본 프로그램이 부른다)
// ---------------------------------------------------------------------
static void cameraEnter() {
  gShotSaving = false;
  gShotMsgUntil = 0;
  shotCountFiles();
}

// 다른 화면으로 갈 때: 연속 찍기를 멈춘다 (카메라 끄기는 본 프로그램의 camPause 가 한다)
static void cameraLeave() {
  shotBurstStop("leave");
  gShotSaving = false;
}

// 카메라 영상을 켜 둘까 (그림판 가운데를 비워 두고 뒤의 영상이 보이게 한다)
static bool cameraWantsVideo() { return gSdOk; }

// 본 프로그램은 이 화면에서는 그림판을 검게 칠하지 않고 투명하게만 지운 뒤 부른다.
// 위·아래 띠만 검게 칠하고 가운데는 비워 둬서 카메라 영상이 보인다.
static void cameraDraw() {
  if (!gSdOk) {
    fillRect(0, 0, SCR_W, SCR_H, C_BG);
    drawTag(T("카메라", "CAMERA"));
    textCenter(T("메모리 카드 없음", "NO MEMORY CARD"), 120, C_AMBER, 24);
    textCenter(T("카드를 꽂고 다시 켜요", "INSERT CARD AND RESET"), 170, C_GREY, 16);
    return;
  }
  // 위 띠
  fillRect(0, 0, SCR_W, 30, C_BG);
  drawTag(T("카메라", "CAMERA"));
  if (gShotBurst) {
    fillCircle(SCR_W - 70, 14, 5, C_RED);
    text(String(gShotBurstCount) + T("장", ""), SCR_W - 60, 6, C_WHITE, 16);
  } else {
    long mb = shotFreeMb();
    if (mb >= 0) {
      String room = gShotLastSize > 0 ? String(T("약 ", "~")) + String((long)((uint64_t)mb * 1024ULL * 1024ULL / gShotLastSize)) + T("장 더", " LEFT")
                                      : String(mb) + "MB";
      text(room, SCR_W - 8 - textWidth(room, 16), 6, C_GREY, 16);
    }
  }
  // 아래 띠
  fillRect(0, SCR_H - 76, SCR_W, 76, C_BG);
  bool msg = gShotMsgUntil && millis() < gShotMsgUntil;
  if (gShotBurst) {
    textCenter(T("연속 찍는 중", "BURST ON"), SCR_H - 70, C_RED, 16);
    textCenter(T("A: 멈추기", "A: STOP"), SCR_H - 48, C_WHITE, 16);
  } else {
    textCenter(T("A: 한 장  ·  A 길게: 연속", "A: PHOTO  A HOLD: BURST"), SCR_H - 70, C_WHITE, 16);
    String cnt = String(T("사진 ", "PHOTOS ")) + String(max(0, gShotSingleCount)) + T("장 · 연속 ", " BURSTS ") + String(max(0, gShotBurstDirs)) + T("개", "");
    if (!msg) textCenter(cnt, SCR_H - 48, C_GREY, 16);
  }
  if (msg && !gShotBurst) textCenter(gShotMsg, SCR_H - 48, gShotMsgColor, 16);
}

// 이 화면에 있을 때 매 바퀴: 연속 찍기 차례가 되면 한 장 찍는다. 다시 그려야 하면 true
static bool cameraTick() {
  unsigned long now = millis();
  bool redraw = false;
  if (gShotMsgUntil && now >= gShotMsgUntil) { gShotMsgUntil = 0; redraw = true; }
  if (!gShotBurst) return redraw;
  if (recBusy()) { shotBurstStop("rec"); return true; }
  if ((long)(now - gShotNextAt) < 0) return redraw;
  gShotNextAt = now + (unsigned long)SHOT_EVERY_SEC * 1000UL;   // 다음 장은 이번 장을 "시작한" 때부터 센다
  char dir[16];
  snprintf(dir, sizeof(dir), "/burst%03d", gShotBurstDir);
  shotShowSaving();
  if (shotSave(dir, gShotBurstCount + 1)) gShotBurstCount++;
  gShotSaving = false;
  if (gShotFailRow >= 3) { shotBurstStop("fail"); shotSay(T("저장이 계속 안 돼요", "SAVE KEEPS FAILING"), C_AMBER, 4000); }
  else if (gShotBurstCount >= SHOT_MAX) shotBurstStop("max");
  else if (shotFreeMb() >= 0 && shotFreeMb() < 20) { shotBurstStop("full"); shotSay(T("카드가 거의 찼어요", "CARD ALMOST FULL"), C_AMBER, 4000); }
  return true;
}

// A 짧게: 연속 찍는 중이면 멈추고, 아니면 한 장
static void cameraActionA() {
  if (gShotBurst) shotBurstStop("button");
  else shotSingle();
}

// A 길게: 연속 찍기 시작 · 찍는 중이면 멈추기
static void cameraHoldA() {
  if (gShotBurst) shotBurstStop("button");
  else shotBurstStart();
}
