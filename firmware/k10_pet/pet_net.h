// 와이파이 연결(켤 때는 기다리지 않고 뒤에서), 인터넷 시간 맞추기, 주소 글자 바꾸기
#pragma once

static bool gWifiOk = false;

// 와이파이 기본 설정 (연결을 시작할 때 한 번)
static void wifiPrepare() {
  WiFi.mode(WIFI_STA);
  // 블루투스를 같이 켤 때는 와이파이 쉬기(절전)를 켜 둬야 한다. 안테나 하나를 둘이 번갈아 쓰기 때문이고, 끄면 판이 멈출 수 있다.
  // 블루투스를 안 쓸 때는 전처럼 쉬기를 꺼서 응답을 빠르게 한다.
#if defined(USE_BLE) && USE_BLE
  WiFi.setSleep(true);
#else
  WiFi.setSleep(false);
#endif
  WiFi.setAutoReconnect(true);
}

// 기억하는 와이파이 (secrets.h). 집을 먼저 찾고, 안 붙으면 둘째(핫스팟)를 찾는다. 붙을 때까지 번갈아 간다.
#ifndef WIFI_SSID2
#define WIFI_SSID2 ""
#endif
#ifndef WIFI_PASS2
#define WIFI_PASS2 ""
#endif
static const unsigned long WIFI_TRY_MS = 12000;   // 하나를 이만큼 기다려 보고 다음 것으로 넘어간다
static int gWifiPick = 0;                          // 지금 찾는 것: 0 = 첫째 · 1 = 둘째
static unsigned long gWifiTryAt = 0;               // 찾기 시작한 때

static bool wifiHasSecond() { return strlen(WIFI_SSID2) > 0; }

static void wifiTry(int pick) {
  gWifiPick = pick;
  gWifiTryAt = millis();
  WiFi.begin(pick ? WIFI_SSID2 : WIFI_SSID, pick ? WIFI_PASS2 : WIFI_PASS);
  Serial.printf("[wifi] trying %d\n", pick + 1);
}

// 찾는 중인 것이 WIFI_TRY_MS 안에 안 붙었으면 다음 것으로 바꾼다 (하나뿐이면 같은 것을 다시)
static void wifiNextIfLate() {
  if (millis() - gWifiTryAt < WIFI_TRY_MS) return;
  WiFi.disconnect();
  wifiTry(wifiHasSecond() ? 1 - gWifiPick : 0);
}

// 와이파이 연결을 "시작만" 한다. 기다리지 않는다 (2026-12-20: 켤 때 재간이 화면이 바로 나오게).
// 붙었는지는 본 프로그램이 돌 때마다 wifiTick 이 본다.
static void wifiStart() {
  if (WiFi.status() == WL_CONNECTED) { gWifiOk = true; return; }
  wifiPrepare();
  wifiTry(0);
}

// 와이파이에 붙을 때까지 기다린다. 버튼을 눌러 서버에 물어야 하는데 아직 안 붙었을 때만 쓴다.
// 기억하는 것을 한 번씩 찾아보고(하나면 12초, 둘이면 24초) 안 붙으면 포기한다. 펫은 계속 돈다.
static bool wifiConnect() {
  if (WiFi.status() == WL_CONNECTED) { gWifiOk = true; return true; }
  wifiPrepare();
  WiFi.disconnect();
  wifiTry(gWifiPick);
  unsigned long start = millis(), wait = WIFI_TRY_MS * (wifiHasSecond() ? 2 : 1);
  while (WiFi.status() != WL_CONNECTED && millis() - start < wait) { wifiNextIfLate(); delay(300); }
  gWifiOk = (WiFi.status() == WL_CONNECTED);
  Serial.println(gWifiOk ? "[wifi] connected" : "[wifi] failed");
  return gWifiOk;
}

// 인터넷에서 지금 시각을 받아 온다 (한국 시간).
static bool gTimeAsked = false;   // 시각 맞추기를 한 번이라도 시작했나
static void timeSync() {
  configTime(TZ_OFFSET_SEC, 0, "pool.ntp.org", "time.google.com");
  gTimeAsked = true;
}

// 본 프로그램이 돌 때마다 부른다. 와이파이가 붙은 순간 시각을 맞추고, 끊겼으면 기억하는 것을 번갈아 다시 찾는다.
// 켤 때 와이파이가 없었다가 나중에 붙어도 시각이 맞춰진다 (전에는 켤 때 못 붙으면 시계·알람이 끝까지 안 됐다).
static void wifiTick() {
  if (WiFi.status() == WL_CONNECTED) {
    if (!gWifiOk) Serial.printf("[wifi] connected to %d at %lums\n", gWifiPick + 1, millis());
    gWifiOk = true;
    gWifiTryAt = millis();   // 끊긴 뒤에도 쓰던 것이 저절로 다시 붙을 시간을 먼저 준다
    if (!gTimeAsked) timeSync();
    return;
  }
  gWifiOk = false;
  wifiNextIfLate();
}

// 서버 이사 (2026-12-24): 옛 서버 srv1869569 는 만료되어 없어졌다. 설정 파일에 옛 주소가 남아 있어도 새 서버로 간다.
// 옛 이름은 나중에 다른 사람 서버가 될 수도 있어서, 암호가 그쪽으로 가지 않게 하는 뜻도 있다.
static String movedUrl(const char *url) {
  String s = url;
  s.replace("srv1869569.hstgr.cloud", "srv2260120.hstgr.cloud");
  return s;
}
static String zeganUrl() { return movedUrl(ZEGAN_URL); }   // 도착 정보 · 유튜브 뮤직
static String petHomeUrl() { return movedUrl(PI_URL); }    // 대화 · 사진첩 · 통역

// 역 이름 같은 한글을 주소에 넣을 수 있는 글자(%EA%B0%95...)로 바꾼다.
static String urlEncode(const char *s) {
  String out;
  const char *hex = "0123456789ABCDEF";
  for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
    unsigned char c = *p;
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.') {
      out += (char)c;
    } else {
      out += '%';
      out += hex[c >> 4];
      out += hex[c & 15];
    }
  }
  return out;
}
