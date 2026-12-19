// 화면 3 · 도착 (만드는 순서 4번)
// Zegan 서버(/api/live/arrivals)에서 가장 빠른 차 두 대를 받아 몇 분 남았는지 보여 준다.
// 곧 도착(ARRIVAL_SOON_MIN 분 안)이면 주황 불. A = 지금 새로 받기
#pragma once

static int  gArrFirst = -1, gArrNext = -1;   // 남은 시간(초). -1 = 모름
static bool gArrMock = false;
static String gArrError = "";
static unsigned long gArrAt = 0;              // 마지막으로 받은 시각 (millis)
static unsigned long gArrBaseMs = 0;           // 받은 순간 (남은 시간을 줄여 가며 보여 줌)
static bool gArrLoading = false;
static int gArrSecDrawn = -2;

static void arrivalFetch() {
  gArrLoading = true;
  gArrError = "";
  if (!gWifiOk && !wifiConnect()) { gArrError = "NO WIFI"; gArrLoading = false; return; }

  WiFiClientSecure client;
  client.setInsecure();   // 인증서 확인을 건너뛴다. 내 서버 주소만 쓰므로 단순하게 했다.
  HTTPClient http;
  String url = String(ZEGAN_URL) + "/api/live/arrivals?type=" + ARRIVAL_TYPE +
               (strcmp(ARRIVAL_TYPE, "subway") == 0 ? "&station=" : "&stop=") + urlEncode(ARRIVAL_ID);
  http.begin(client, url);
  http.setTimeout(10000);
  if (strlen(ZEGAN_PASS) > 0) http.addHeader("x-live-pass", ZEGAN_PASS);
  int code = http.GET();
  if (code != 200) {
    gArrError = code == 401 ? "WRONG PASSCODE" : "SERVER " + String(code);
    http.end();
    gArrLoading = false;
    return;
  }
  String body = http.getString();
  http.end();

  JsonDocument doc;
  if (deserializeJson(doc, body.c_str(), body.length())) { gArrError = "BAD DATA"; gArrLoading = false; return; }
  gArrMock = String((const char *)(doc["mode"] | "")) == "mock";

  // 아직 떠나지 않은 차 중 가장 빠른 두 대
  int best = -1, second = -1;
  for (JsonObject r : doc["rows"].as<JsonArray>()) {
    if (r["etaSec"].isNull()) continue;
    int away = r["away"] | 0;
    if (away == -1) continue;
    int s = r["etaSec"] | -1;
    if (s < 0) continue;
    if (best < 0 || s < best) { second = best; best = s; }
    else if (second < 0 || s < second) { second = s; }
  }
  gArrFirst = best;
  gArrNext = second;
  gArrAt = millis();
  gArrBaseMs = gArrAt;
  if (best < 0) gArrError = "NO TRAIN NOW";
  gArrLoading = false;
}

// 받은 뒤 흐른 시간만큼 뺀 남은 초
static int arrivalLeft(int sec) {
  if (sec < 0) return -1;
  int passed = (millis() - gArrBaseMs) / 1000;
  return max(0, sec - passed);
}

static void arrivalDraw() {
  drawTag("ARRIVAL");
  text(ARRIVAL_LABEL, 8, 30, C_WHITE, 16);
  if (gArrMock) text("TEST DATA", 150, 6, C_AMBER, 16);

  if (gArrLoading || (gArrFirst < 0 && gArrError.length() == 0)) {
    textCenter("LOADING...", 130, C_GREY, 24);
  } else if (gArrError.length()) {
    textCenter(gArrError, 120, C_AMBER, 24);
    textCenter("A: TRY AGAIN", 268, C_GREY, 16);
  } else {
    int left = arrivalLeft(gArrFirst);
    int min = (left + 59) / 60;
    bool soon = left >= 0 && min <= ARRIVAL_SOON_MIN;
    String big = left <= 30 ? String("NOW") : String(min) + " MIN";
    textCenter(big, 100, soon ? C_ORANGE : C_WHITE, 24);
    textCenter(big, 101, soon ? C_ORANGE : C_WHITE, 24);
    int next = arrivalLeft(gArrNext);
    if (next >= 0) textCenter("NEXT " + String((next + 59) / 60) + " MIN", 150, C_GREY, 16);
    textCenter(soon ? "LEAVE NOW" : "TAKE YOUR TIME", 200, soon ? C_ORANGE : C_GREEN, 16);
    textCenter("A: REFRESH", 268, C_GREY, 16);
    led(soon ? C_ORANGE : 0x000000);
    gArrSecDrawn = left;
  }
}

static bool arrivalTick() {
  // 도착 화면에 있으면 ARRIVAL_REFRESH_MIN 분마다 새로 받는다
  if (gArrAt == 0 || millis() - gArrAt >= (unsigned long)ARRIVAL_REFRESH_MIN * 60000UL) {
    arrivalFetch();
    return true;
  }
  int left = arrivalLeft(gArrFirst);
  // 1분 단위가 바뀔 때만 다시 그린다
  if (left >= 0 && (left + 59) / 60 != (gArrSecDrawn + 59) / 60) return true;
  return false;
}

// 도착 화면에 들어올 때, 받은 지 30초가 넘었으면 새로 받는다
static void arrivalEnter() {
  if (gArrAt == 0 || millis() - gArrAt > 30000) { gArrAt = 0; gArrLoading = true; }
}

// A = 지금 새로 받기
static void arrivalActionA() {
  gArrLoading = true;
  gArrAt = 0;   // 다음 tick 에서 바로 받는다
}
