// 도착 정보와 "나갈 시각" (zegan-alerts 서버 기능을 K10으로 가져옴)
//   구간: config.h 의 구간 1개 + 서버의 텔레그램 「지금 출발」 알림 구간 (최대 4개, ZEGAN_PASS 가 있을 때)
//   나갈 시각: 도착까지 남은 분 − 걷는 분. 서버 알림과 같은 계산이다.
//   알림 시간대 안이면 어느 화면에 있든 1분마다 받아 보고, 나갈 때가 되면 펫이 뛰며 알린다.
// 서버와 배포는 건드리지 않는다. 서버에 이미 있는 /api/live/arrivals 와 /api/live/alert(읽기만)를 쓴다.
#pragma once

// ---------------------------------------------------------------------
// 구간
// ---------------------------------------------------------------------
struct TripRoute {
  String type;          // subway · gbus · sbus
  String target;        // 역 이름 또는 정류소 번호
  String label;         // 화면 이름 (영어·숫자)
  int walk = 0;         // 걷는 분
  String keys[6];       // 탈 노선 (비면 전체)
  int nKeys = 0;
  uint8_t days = 0x7F;  // 요일 (1<<0 = 일요일 … 1<<6 = 토요일)
  int from = -1, to = -1;   // 알림 시간대 (분). -1 = 없음
  int lead = 1;         // 나갈 시각 몇 분 전부터 알릴까
  bool fromServer = false;
};

static const int MAX_ROUTES = 5;
static TripRoute gRoutes[MAX_ROUTES];
static int gRouteN = 0;
static int gRouteCur = 0;

// "18:05" → 1085. 비었거나 이상하면 -1
static int hhmmToMin(const char *s) {
  if (!s || strlen(s) != 5 || s[2] != ':') return -1;
  int h = (s[0] - '0') * 10 + (s[1] - '0'), m = (s[3] - '0') * 10 + (s[4] - '0');
  if (h < 0 || h > 23 || m < 0 || m > 59) return -1;
  return h * 60 + m;
}

static void splitKeys(TripRoute &r, const char *csv) {
  r.nKeys = 0;
  String cur;
  for (const char *p = csv; ; p++) {
    if (*p == ',' || *p == 0) {
      cur.trim();
      if (cur.length() && r.nKeys < 6) r.keys[r.nKeys++] = cur;
      cur = "";
      if (*p == 0) break;
    } else {
      cur += *p;
    }
  }
}

static void tripSetup() {
  TripRoute &r = gRoutes[0];
  r.type = ARRIVAL_TYPE;
  r.target = ARRIVAL_ID;
  r.label = ARRIVAL_LABEL;
  r.walk = ARRIVAL_WALK_MIN;
  splitKeys(r, ARRIVAL_LINES);
  const char *days = ARRIVAL_DAYS;
  if (strlen(days)) {
    r.days = 0;
    for (const char *p = days; *p; p++) if (*p >= '0' && *p <= '6') r.days |= 1 << (*p - '0');
  }
  r.from = hhmmToMin(ARRIVAL_FROM);
  r.to = hhmmToMin(ARRIVAL_TO);
  r.lead = LEAVE_LEAD_MIN;
  r.fromServer = false;
  gRouteN = 1;
}

// 지금(한국 시각)이 이 구간의 알림 시간대 안인가. 시간을 모르면 false
static bool routeActive(const TripRoute &r) {
  if (r.from < 0 || r.to <= r.from) return false;
  struct tm t;
  if (!getLocalTime(&t, 0)) return false;
  int m = t.tm_hour * 60 + t.tm_min;
  return (r.days & (1 << t.tm_wday)) && m >= r.from && m < r.to;
}

// ---------------------------------------------------------------------
// 서버 요청
// ---------------------------------------------------------------------
// 녹음하는 동안에는 서버에 묻지 않는다.
// 녹음(마이크 → 메모리 카드)과 보안 연결은 둘 다 메모리를 많이 써서, 겹치면 화면이 오래 멈추거나 저장이 실패할 수 있다.
// 쉬는 동안 도착 화면은 받아 둔 정보를 보여 주고, 나갈 시각 알림과 가사 묻기도 녹음이 끝난 뒤에 다시 한다.
static bool recBusy();   // screen4_recorder.h 에 있다
static bool netPaused() { return recBusy(); }

static int httpGetJson(const String &url, JsonDocument &doc, int timeoutMs) {
  if (!gWifiOk && WiFi.status() != WL_CONNECTED) return -1;
  if (netPaused()) { Serial.println("[net] skip: recording"); return -3; }
  unsigned long t0 = millis();
  WiFiClientSecure client;
  client.setInsecure();   // 인증서 확인을 건너뛴다. 내 서버 주소만 쓰므로 단순하게 했다.
  // 보안 연결(인사 나누기)을 기다리는 시간. 정하지 않으면 기본이 2분이라, 메모리가 모자랄 때 화면이 수십 초 멈췄다.
  client.setHandshakeTimeout((timeoutMs + 999) / 1000);
  HTTPClient http;
  http.begin(client, url);
  http.setConnectTimeout(timeoutMs);
  http.setTimeout(timeoutMs);
  if (strlen(ZEGAN_PASS) > 0) http.addHeader("x-live-pass", ZEGAN_PASS);
  int code = http.GET();
  if (code == 200) {
    String body = http.getString();
    if (deserializeJson(doc, body.c_str(), body.length())) code = -2;
  }
  http.end();
  // 시리얼 모니터: 무엇을 물었고, 몇 초 걸렸고, 그때 남은 메모리 (주소의 ? 뒤는 찍지 않는다)
  int q = url.indexOf('?');
  int h = url.indexOf('/', 8);
  String path = url.substring(h < 0 ? 0 : h, q < 0 ? url.length() : q);
  Serial.printf("[net] %s -> %d, %lums, heap %uk\n", path.c_str(), code, millis() - t0, (unsigned)(ESP.getFreeHeap() / 1024));
  return code;
}

// 서버의 텔레그램 알림 구간을 읽어 온다 (읽기만, 바꾸지 않는다). 30분마다.
static unsigned long gPlansAt = 0;
static void loadServerPlans() {
  gPlansAt = millis();
  if (!USE_SERVER_PLANS || strlen(ZEGAN_PASS) == 0) return;
  JsonDocument doc;
  int code = httpGetJson(String(ZEGAN_URL) + "/api/live/alert", doc, 6000);
  if (code != 200) { Serial.printf("[trip] plans %d\n", code); return; }
  gRouteN = 1;   // config 구간은 남기고 서버 구간만 새로
  int n = 0;
  for (JsonObject p : doc["plans"].as<JsonArray>()) {
    if (gRouteN >= MAX_ROUTES) break;
    TripRoute &r = gRoutes[gRouteN];
    r = TripRoute();
    r.type = (const char *)(p["type"] | "");
    r.target = (const char *)(p["target"] | "");
    if (!r.type.length() || !r.target.length()) continue;
    ++n;
    r.label = T(String((const char *)(p["name"] | "")), "PLAN " + String(n));   // 한글 글꼴이면 서버의 구간 이름 그대로
    r.walk = p["walk"] | 0;
    r.lead = p["lead"] | 1;
    for (JsonVariant k : p["keys"].as<JsonArray>()) {
      if (r.nKeys < 6) r.keys[r.nKeys++] = String((const char *)(k | ""));
    }
    r.days = 0;
    for (JsonVariant d : p["days"].as<JsonArray>()) {
      int v = d | -1;
      if (v >= 0 && v <= 6) r.days |= 1 << v;
    }
    r.from = hhmmToMin(p["from"] | "");
    r.to = hhmmToMin(p["to"] | "");
    r.fromServer = true;
    gRouteN++;
  }
  if (gRouteCur >= gRouteN) gRouteCur = 0;
  Serial.printf("[trip] %d routes (%d from server)\n", gRouteN, gRouteN - 1);
}

// ---------------------------------------------------------------------
// 도착 정보 (지금 고른 구간)
// ---------------------------------------------------------------------
struct TripCar {
  char kind = 'T';      // T 전철 · B 버스
  String name, line, updn, key;
  int etaSec = -1;
};

static TripCar gCars[3];
static int gCarN = 0;
static String gTripError = "";
static bool gTripMock = false;
static bool gTripLoading = false;
static unsigned long gTripAt = 0;     // 마지막으로 받은 시각 (millis). 0 = 아직
static int gTripRoute = -1;           // 받아 둔 정보가 어느 구간 것인가

static bool keyMatches(const TripRoute &r, const String &key, const String &line, const String &name) {
  if (r.nKeys == 0) return true;
  for (int i = 0; i < r.nKeys; i++) {
    if (r.keys[i] == key || r.keys[i] == line || r.keys[i] == name) return true;
  }
  return false;
}

static void tripFetch(int timeoutMs = 10000) {
  gTripLoading = false;
  gTripError = "";
  if (gRouteN == 0) tripSetup();
  const TripRoute &r = gRoutes[gRouteCur];
  if (!gWifiOk && !wifiConnect()) { gTripError = T("와이파이 없음", "NO WIFI"); gTripAt = millis(); gTripRoute = gRouteCur; return; }

  String url = String(ZEGAN_URL) + "/api/live/arrivals?type=" + r.type +
               (r.type == "subway" ? "&station=" : "&stop=") + urlEncode(r.target.c_str());
  JsonDocument doc;
  int code = httpGetJson(url, doc, timeoutMs);
  gTripAt = millis();
  gTripRoute = gRouteCur;
  gCarN = 0;
  if (code != 200) {
    gTripError = code == 401 ? T("암호가 틀려요", "WRONG PASSCODE") : code == -2 ? T("정보가 이상해요", "BAD DATA") : T("서버 오류 ", "SERVER ") + String(code);
    return;
  }
  gTripMock = String((const char *)(doc["mode"] | "")) == "mock";

  // 고른 노선만, 아직 떠나지 않은 차를 빠른 순서로 3대
  for (JsonObject row : doc["rows"].as<JsonArray>()) {
    int away = row["away"].isNull() ? 99 : (int)(row["away"] | 99);
    if (away == -1) continue;
    int s = row["etaSec"].isNull() ? (away == 0 ? 0 : -1) : (int)(row["etaSec"] | -1);
    if (s < 0) continue;
    TripCar c;
    c.kind = String((const char *)(row["kind"] | "T")) == "B" ? 'B' : 'T';
    c.name = (const char *)(row["name"] | "");
    c.line = (const char *)(row["line"] | "");
    c.updn = (const char *)(row["updn"] | "");
    c.key = (const char *)(row["key"] | "");
    c.etaSec = s;
    if (!keyMatches(r, c.key, c.line, c.name)) continue;
    // 빠른 순서로 끼워 넣기
    int at = gCarN < 3 ? gCarN : 3;
    for (int i = 0; i < gCarN && i < 3; i++) if (s < gCars[i].etaSec) { at = i; break; }
    if (at >= 3) continue;
    for (int i = (gCarN < 3 ? gCarN : 2); i > at; i--) gCars[i] = gCars[i - 1];
    gCars[at] = c;
    if (gCarN < 3) gCarN++;
  }
  if (gCarN == 0) gTripError = T("지금 오는 차 없음", "NO RIDE NOW");
}

// 받은 뒤 흐른 만큼 뺀 남은 초
static int carLeft(const TripCar &c) {
  if (c.etaSec < 0) return -1;
  int passed = (int)((millis() - gTripAt) / 1000);
  return c.etaSec - passed > 0 ? c.etaSec - passed : 0;
}

// 화면에 보일 이름 (한글 노선 이름은 화면에 안 보여서 영어로 바꾼다)
static bool isAscii(const String &s) {
  for (unsigned i = 0; i < s.length(); i++) if ((unsigned char)s.c_str()[i] >= 0x80) return false;
  return true;
}

static String carLabel(const TripCar &c) {
#if KOREAN_TEXT
  // 한글 글꼴이면 서버가 준 이름 그대로: "버스 7016", "2호선 신도림행"
  if (c.kind == 'B') return "버스 " + c.name;
  return c.line.length() ? c.line + " " + c.name : c.name;
#endif
  if (c.kind == 'B') return isAscii(c.name) && c.name.length() ? "BUS " + c.name : String("BUS");
  String out;
  const char *l = c.line.c_str();
  if (l[0] >= '0' && l[0] <= '9') { out = "LINE "; for (; *l >= '0' && *l <= '9'; l++) out += *l; }
  else if (isAscii(c.line) && c.line.length()) out = c.line;
  else out = "TRAIN";
  if (c.updn == "상행") out += " UP";
  else if (c.updn == "하행") out += " DOWN";
  else if (c.updn == "내선") out += " IN";
  else if (c.updn == "외선") out += " OUT";
  return out;
}

// 나갈 차와 남는 분. 걸어가서 탈 수 있는 첫 차를 고른다. 없으면 idx = -1
struct LeavePick { int idx = -1; int spare = -1; };
static LeavePick leavePick() {
  LeavePick p;
  if (gTripRoute < 0 || gTripError.length()) return p;
  int walk = gRoutes[gTripRoute].walk;
  for (int i = 0; i < gCarN; i++) {
    int left = carLeft(gCars[i]);
    if (left < 0) continue;
    int min = (left + 59) / 60;
    int spare = min - walk;
    if (spare >= 0) { p.idx = i; p.spare = spare; return p; }
  }
  return p;
}

// "LEAVE 18:05" (시간을 모르면 "LEAVE IN 5 MIN")
static String leaveText(const LeavePick &p) {
  if (p.idx < 0) return T("놓쳤어, 다음 차!", "MISSED, WAIT NEXT");
  if (p.spare <= 1) return T("지금 나가!", "LEAVE NOW!");
  struct tm t;
  if (getLocalTime(&t, 0)) {
    int m = t.tm_hour * 60 + t.tm_min + p.spare;
    m %= 24 * 60;
    return T(two(m / 60) + ":" + two(m % 60) + "에 나가요", "LEAVE " + two(m / 60) + ":" + two(m % 60));
  }
  return T(String(p.spare) + "분 뒤 나가요", "LEAVE IN " + String(p.spare) + " MIN");
}

static const char *leaveMood(const LeavePick &p) {
  if (p.idx < 0) return T("다음 차 타요", "TAKE THE NEXT ONE");
  if (p.spare <= 1) return T("얼른얼른!", "GO GO GO!");
  if (p.spare <= 4) return T("슬슬 준비해요", "GET READY");
  return T("여유 있어요", "TAKE YOUR TIME");
}

// ---------------------------------------------------------------------
// 어느 화면에 있든 도는 일: 알림 시간대 구간을 1분마다 보고, 나갈 때면 알림을 세운다
// ---------------------------------------------------------------------
static bool gLeaveAlertPending = false;
static String gLeaveAlertLabel = "";
static String gAlertedKey = "";
static unsigned long gAlertedUntil = 0;
static int gAutoRoute = -1;
static unsigned long gLeaveCheckAt = 0;

static int activeRoute() {
  for (int i = 1; i < gRouteN; i++) if (routeActive(gRoutes[i])) return i;   // 서버 구간 먼저
  if (gRouteN > 0 && routeActive(gRoutes[0])) return 0;
  return -1;
}

static void tripBackgroundTick(bool onArrivalScreen) {
  if (BUILD_STEP < 4) return;
  if (gRouteN == 0) tripSetup();
  unsigned long now = millis();
  bool paused = netPaused();   // 녹음 중: 새로 받기만 쉬고, 받아 둔 정보로 나갈 시각 알림은 그대로 한다
  if (!paused && gWifiOk && (gPlansAt == 0 || now - gPlansAt >= 30UL * 60000UL)) loadServerPlans();

  int act = activeRoute();
  if (act >= 0 && act != gAutoRoute) { gRouteCur = act; gTripAt = 0; }   // 시간대가 시작되면 그 구간을 보여 준다
  gAutoRoute = act;
  if (act < 0) return;

  // 도착 화면에 있으면 화면이 직접 받는다
  if (!paused && !onArrivalScreen && (gTripAt == 0 || gTripRoute != gRouteCur || now - gTripAt >= (unsigned long)ARRIVAL_REFRESH_MIN * 60000UL)) {
    tripFetch(5000);
  }
  if (gTripRoute != act) return;

#if LEAVE_ALERT
  if (now - gLeaveCheckAt < 5000) return;
  gLeaveCheckAt = now;
  LeavePick p = leavePick();
  if (p.idx < 0) return;
  const TripRoute &r = gRoutes[gTripRoute];
  if (p.spare > r.lead) return;
  const TripCar &c = gCars[p.idx];
  if (c.key == gAlertedKey && now < gAlertedUntil) return;   // 같은 차는 한 번만
  gAlertedKey = c.key;
  gAlertedUntil = now + (unsigned long)carLeft(c) * 1000UL + 60000UL;
  gLeaveAlertLabel = carLabel(c);
  gLeaveAlertPending = true;
  Serial.printf("[trip] leave now: %s\n", gLeaveAlertLabel.c_str());
#endif
}

static bool tripTakeLeaveAlert() {
  if (!gLeaveAlertPending) return false;
  gLeaveAlertPending = false;
  return true;
}
