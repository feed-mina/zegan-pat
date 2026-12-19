// 와이파이 연결, 인터넷 시간 맞추기, 주소 글자 바꾸기
#pragma once

static bool gWifiOk = false;

// 와이파이에 붙는다. 15초 안에 못 붙으면 포기하고 펫은 계속 돈다.
static bool wifiConnect() {
  if (WiFi.status() == WL_CONNECTED) { gWifiOk = true; return true; }
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) delay(300);
  gWifiOk = (WiFi.status() == WL_CONNECTED);
  Serial.println(gWifiOk ? "[wifi] connected" : "[wifi] failed");
  return gWifiOk;
}

// 인터넷에서 지금 시각을 받아 온다 (한국 시간).
static void timeSync() {
  configTime(TZ_OFFSET_SEC, 0, "pool.ntp.org", "time.google.com");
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
