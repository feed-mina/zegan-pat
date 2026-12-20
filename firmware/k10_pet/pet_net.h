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

// 와이파이 연결을 "시작만" 한다. 기다리지 않는다 (2026-12-20: 켤 때 재간이 화면이 바로 나오게).
// 붙었는지는 본 프로그램이 돌 때마다 wifiTick 이 본다.
static void wifiStart() {
  if (WiFi.status() == WL_CONNECTED) { gWifiOk = true; return; }
  wifiPrepare();
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.println("[wifi] connecting in background");
}

// 와이파이에 붙을 때까지 기다린다 (길어야 15초). 버튼을 눌러 서버에 물어야 하는데 아직 안 붙었을 때만 쓴다.
// 15초 안에 못 붙으면 포기하고 펫은 계속 돈다.
static bool wifiConnect() {
  if (WiFi.status() == WL_CONNECTED) { gWifiOk = true; return true; }
  wifiPrepare();
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) delay(300);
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

// 본 프로그램이 돌 때마다 부른다. 와이파이가 붙은 순간 시각을 맞추고, 끊겼으면 30초마다 다시 붙어 본다.
// 켤 때 와이파이가 없었다가 나중에 붙어도 시각이 맞춰진다 (전에는 켤 때 못 붙으면 시계·알람이 끝까지 안 됐다).
static void wifiTick() {
  static unsigned long lastTry = 0;
  bool up = WiFi.status() == WL_CONNECTED;
  if (up) {
    if (!gWifiOk) Serial.printf("[wifi] connected at %lums\n", millis());
    gWifiOk = true;
    if (!gTimeAsked) timeSync();
    return;
  }
  gWifiOk = false;
  if (millis() - lastTry > 30000) {
    lastTry = millis();
    WiFi.reconnect();
  }
}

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
