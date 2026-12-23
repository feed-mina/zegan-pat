// 펫의 기분·에너지와 방 날씨 (가이드 2판 1·2단계)
// K10 혼자 돈다. 켤 때마다 기분 60, 에너지 80에서 시작한다 (껐다 켜면 잊어도 되는 순간 반응용 숫자).
// 어느 화면에 있든 계속 돈다. 표정 화면에서만 얼굴로 보인다.
#pragma once

// ---------------------------------------------------------------------
// 시간 (FAST_TEST = 1 이면 모두 1~2분)
// ---------------------------------------------------------------------
static const unsigned long MIN_MS = 60000UL;
#if FAST_TEST
static const unsigned long PET_TICK_MS = 1 * MIN_MS;
static const unsigned long QUIET_MS = 1 * MIN_MS;
static const unsigned long BIG_EVENT_MIN_MS = 1 * MIN_MS;
static const unsigned long BIG_EVENT_MAX_MS = 2 * MIN_MS;
#else
static const unsigned long PET_TICK_MS = PET_TICK_MIN * MIN_MS;
static const unsigned long QUIET_MS = QUIET_MIN * MIN_MS;
static const unsigned long BIG_EVENT_MIN_MS = BIG_EVENT_MIN_MIN * MIN_MS;
static const unsigned long BIG_EVENT_MAX_MS = BIG_EVENT_MAX_MIN * MIN_MS;
#endif

// ---------------------------------------------------------------------
// 기분 · 에너지 (0~100)
// ---------------------------------------------------------------------
static int gMoodVal = 60;
static int gEnergy = 80;
static uint16_t gPetVersion = 1;    // 값이 바뀔 때마다 1씩 오른다 (화면이 다시 그릴지 판단)

static int clampInt(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// 한 번의 자극으로 끝까지 가지 않게 한 번에 최대 ±10
static void changeMood(int delta) {
  int v = clampInt(gMoodVal + clampInt(delta, -10, 10), 0, 100);
  if (v != gMoodVal) { gMoodVal = v; gPetVersion++; }
  Serial.printf("[pet] mood %d energy %d\n", gMoodVal, gEnergy);
}

static void changeEnergy(int delta) {
  int v = clampInt(gEnergy + clampInt(delta, -10, 10), 0, 100);
  if (v != gEnergy) { gEnergy = v; gPetVersion++; }
}

// ---------------------------------------------------------------------
// 방 날씨 (판 위 온습도 센서 AHT20). 시계 화면도 같은 값을 쓴다.
// ---------------------------------------------------------------------
static AHT20 aht20;
static float gTemp = NAN, gHum = NAN;
static uint16_t gRoomVersion = 0;   // 온도·습도 숫자가 바뀔 때마다 오른다
static unsigned long gRoomReadAt = 0;

enum Room { ROOM_UNKNOWN = 0, ROOM_OK, ROOM_COMFY, ROOM_HOT, ROOM_HUMID, ROOM_COLD };
static Room gRoom = ROOM_UNKNOWN;

static Room roomFrom(float t, float h) {
  if (isnan(t) || isnan(h)) return ROOM_UNKNOWN;
  if (t > HOT_C) return ROOM_HOT;
  if (h > HUMID_PCT) return ROOM_HUMID;
  if (t < COLD_C) return ROOM_COLD;
  if (t >= COMFY_T_LOW && t <= COMFY_T_HIGH && h >= COMFY_H_LOW && h <= COMFY_H_HIGH) return ROOM_COMFY;
  return ROOM_OK;
}

// 온도 센서가 뜨거워지는 칩과 같은 판에 있어서 방보다 높게 나온다 (다른 K10 사용자: 5분 뒤 온도 +5도, 습도 -15%).
// 그래서 TEMP_FIX_C 만큼 뺀다. 막 켰을 때는 아직 안 뜨거우니 조금씩 늘려서 뺀다 (2분에 63%, 6분에 95%).
// 습도도 고친다: 물기는 그대로인데 센서 둘레만 더우면 습도가 낮게 나온다. 온도에 따른 공기의 물 담는 양(마그누스 식)으로 되돌린다.
#ifndef TEMP_FIX_C
#define TEMP_FIX_C 5.0   // 예전 config.h 를 그대로 쓸 때
#endif
static void roomFix(float &t, float &h, unsigned long upMs) {
  float room = t - (float)(TEMP_FIX_C) * (1.0f - expf(-(float)upMs / 120000.0f));
  h *= expf(17.62f * t / (243.12f + t) - 17.62f * room / (243.12f + room));
  h = h < 0 ? 0 : h > 100 ? 100 : h;
  t = room;
}

// 5초마다 한 번 읽는다
static void roomRead() {
  unsigned long now = millis();
  if (gRoomReadAt != 0 && now - gRoomReadAt < 5000) return;
  gRoomReadAt = now;
  float t = aht20.getData(AHT20::eAHT20TempC);
  float h = aht20.getData(AHT20::eAHT20HumiRH);
  float rawT = t, rawH = h;
  roomFix(t, h, now);
  if (isnan(gTemp) || fabs(t - gTemp) >= 0.1 || fabs(h - gHum) >= 1.0) gRoomVersion++;
  gTemp = t;
  gHum = h;
  Room r = roomFrom(t, h);
  if (r != gRoom) {
    gRoom = r;
    gPetVersion++;
    Serial.printf("[room] %.1fC %.0f%% (sensor %.1fC %.0f%%) -> %d\n", t, h, rawT, rawH, (int)r);
  }
}

// ---------------------------------------------------------------------
// 밤 (시간을 알 때만. 1단계처럼 와이파이를 안 쓰면 시간을 몰라서 밤 규칙은 쉰다)
// ---------------------------------------------------------------------
static bool isNight() {
  struct tm t;
  if (!getLocalTime(&t, 0)) return false;
  return t.tm_hour >= NIGHT_START_HOUR || t.tm_hour < NIGHT_END_HOUR;
}

static bool isDark() { return k10.readALS() < DARK_LUX; }

// 펫이 자는 중인가 (30초 가만히 둬서 잠듦 · LYING_SLEEPS 1 일 때 눕혀 둠. 표정 화면이 알려 준다)
static bool gPetAsleep = false;

// ---------------------------------------------------------------------
// 10분마다 저절로 바뀌는 값 (가이드 03 구역)
//   깨어 있으면 에너지 −2 (추우면 −4) · 자면 +5
//   더움 / 습함 기분 −2 · 쾌적 기분 +1
// ---------------------------------------------------------------------
static unsigned long gPetTickAt = 0;

static void petBackgroundTick() {
  roomRead();
  unsigned long now = millis();
  if (gPetTickAt == 0) { gPetTickAt = now; return; }
  if (now - gPetTickAt < PET_TICK_MS) return;
  gPetTickAt = now;

  bool asleep = gPetAsleep || isDark() || isNight();
  if (asleep) changeEnergy(+5);
  else changeEnergy(gRoom == ROOM_COLD ? -4 : -2);

  if (gRoom == ROOM_HOT || gRoom == ROOM_HUMID) changeMood(-2);
  else if (gRoom == ROOM_COMFY) changeMood(+1);
}
