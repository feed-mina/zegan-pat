// 화면 2 · 시계와 방 날씨 (만드는 순서 2번)
// 시간은 인터넷에서 맞추고, 온도·습도는 판 위 센서(AHT20)에서 읽는다. A = 화면 밝기
#pragma once

static AHT20 aht20;
static float gTemp = NAN, gHum = NAN;
static unsigned long gClockReadAt = 0;
static int gClockMinDrawn = -1;

static void clockDraw() {
  drawTag("CLOCK");
  struct tm t;
  if (getLocalTime(&t, 50)) {
    String hm = two(t.tm_hour) + ":" + two(t.tm_min);
    // 큰 시계: 24 크기 글자를 두 번 겹쳐 두껍게 보이게 한다
    textCenter(hm, 92, C_WHITE, 24);
    textCenter(hm, 93, C_WHITE, 24);
    String date = String(t.tm_mon + 1) + "/" + String(t.tm_mday);
    static const char *wd[7] = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };
    textCenter(date + "  " + wd[t.tm_wday], 130, C_GREY, 16);
    gClockMinDrawn = t.tm_min;
  } else {
    textCenter(gWifiOk ? "SETTING TIME..." : "NO WIFI", 100, C_AMBER, 16);
  }

  fillRect(20, 170, 200, 1, 0x3A3F48);
  if (!isnan(gTemp)) {
    text("TEMP", 30, 190, C_GREY, 16);
    text(String(gTemp, 1) + " C", 30, 212, C_WHITE, 24);
    text("HUMID", 140, 190, C_GREY, 16);
    text(String((int)round(gHum)) + " %", 140, 212, C_WHITE, 24);
  } else {
    textCenter("READING ROOM...", 200, C_GREY, 16);
  }
  static const char *lv[3] = { "DIM", "NORMAL", "BRIGHT" };
  textCenter(String("A: BRIGHTNESS ") + lv[gBright], 268, C_GREY, 16);
}

static bool clockTick() {
  unsigned long now = millis();
  bool changed = false;
  if (gClockReadAt == 0 || now - gClockReadAt >= 5000) {
    gClockReadAt = now;
    float t = aht20.getData(AHT20::eAHT20TempC);
    float h = aht20.getData(AHT20::eAHT20HumiRH);
    if (fabs(t - gTemp) >= 0.1 || isnan(gTemp)) changed = true;
    gTemp = t; gHum = h;
  }
  struct tm tm;
  if (getLocalTime(&tm, 0) && tm.tm_min != gClockMinDrawn) changed = true;
  return changed;
}

// A = 화면 밝기 (어둡게 → 보통 → 밝게)
static void clockActionA() {
  gBright = (gBright + 1) % 3;
}
