// 화면 2 · 시계와 방 날씨 (만드는 순서 2번)
// 시간은 인터넷에서 맞추고, 온도·습도는 판 위 센서(AHT20)에서 읽는다. A = 화면 밝기
#pragma once

// 온도·습도 값(gTemp, gHum)은 pet_mood.h 가 5초마다 읽어 둔다
static uint16_t gClockRoomShown = 0xFFFF;
static int gClockMinDrawn = -1;

static void clockDraw() {
  drawTag(T("시계", "CLOCK"));
  struct tm t;
  if (getLocalTime(&t, 50)) {
    String hm = two(t.tm_hour) + ":" + two(t.tm_min);
    // 큰 시계: 24 크기 글자를 두 번 겹쳐 두껍게 보이게 한다
    textCenter(hm, 92, C_WHITE, 24);
    textCenter(hm, 93, C_WHITE, 24);
    String date = String(t.tm_mon + 1) + "/" + String(t.tm_mday);
    static const char *wd[7] = { T("일요일", "SUN"), T("월요일", "MON"), T("화요일", "TUE"), T("수요일", "WED"), T("목요일", "THU"), T("금요일", "FRI"), T("토요일", "SAT") };
    textCenter(date + "  " + wd[t.tm_wday], 130, C_GREY, 16);
    gClockMinDrawn = t.tm_min;
  } else {
    textCenter(gWifiOk ? T("시간 맞추는 중...", "SETTING TIME...") : T("와이파이 없음", "NO WIFI"), 100, C_AMBER, 16);
  }

  fillRect(20, 170, 200, 1, 0x3A3F48);
  gClockRoomShown = gRoomVersion;
  if (!isnan(gTemp)) {
    text(T("온도", "TEMP"), 30, 190, C_GREY, 16);
    text(String(gTemp, 1) + " C", 30, 212, C_WHITE, 24);
    text(T("습도", "HUMID"), 140, 190, C_GREY, 16);
    text(String((int)round(gHum)) + " %", 140, 212, C_WHITE, 24);
  } else {
    textCenter(T("방 날씨 읽는 중...", "READING ROOM..."), 200, C_GREY, 16);
  }
  static const char *lv[3] = { T("어둡게", "DIM"), T("보통", "NORMAL"), T("밝게", "BRIGHT") };
  textCenter(String(T("A: 밝기 ", "A: BRIGHTNESS ")) + lv[gBright], 268, C_GREY, 16);
}

static bool clockTick() {
  bool changed = gRoomVersion != gClockRoomShown;
  struct tm tm;
  if (getLocalTime(&tm, 0) && tm.tm_min != gClockMinDrawn) changed = true;
  return changed;
}

// A = 화면 밝기 (어둡게 → 보통 → 밝게)
static void clockActionA() {
  gBright = (gBright + 1) % 3;
}
