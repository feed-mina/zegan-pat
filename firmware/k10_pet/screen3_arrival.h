// 화면 3 · 나갈 준비와 버스 곧 도착 (만드는 순서 4번 + zegan-alerts 기능, 디자인은 재간이 가이드 3단계)
// 크림 바탕 카드: 구간 이름표 → 큰 "나갈 시각" → 남은 여유 막대 → 다음 차 2대 (노선 배지 + 남은 분)
// 곧 나가야 하면(남는 분 < ARRIVAL_SOON_MIN) 노란 화면 "지금 나가요!" + 주황 불.
// A = 다음 구간 (구간이 하나면 새로 받기)
// 받아 오기·계산은 pet_trip.h 에 있다.
#pragma once

static int gArrMinDrawn = -2;

// 노선 배지 ("7016", "2호선"). 돌려주는 값 = 너비
static int routeBadge(int x, int y, const TripCar &c) {
  String b = c.kind == 'B' ? c.name : (c.line.length() ? c.line : c.name);
  if (b.length() == 0) b = c.kind == 'B' ? T("버스", "BUS") : T("전철", "TRAIN");
  int w = textWidth(b, 16) + 16;
  if (w < 44) w = 44;
  roundRect(x, y, w, 22, 11, C_BUS);
  textCenterAt(b, x + w / 2, y + 3, C_WHITE, 16);
  return w;
}

// 배지 옆 설명 ("버스" 또는 "신도림행")
static String routeRest(const TripCar &c) {
  if (c.kind == 'B') return T("버스", "BUS");
  return c.line.length() ? c.name : String("");
}

// 새로 못 받아서 예전 정보를 보여 줄 때, 오른쪽 위에 "14:53 기준"
static void arrivalDrawOld(uint32_t color) {
  if (!tripIsOld()) return;
  String s = gTripDataMin >= 0 ? hhmm(gTripDataMin) + T(" 기준", " DATA") : String(T("조금 전 정보", "OLD DATA"));
  text(s, SCR_W - 10 - textWidth(s, 16), 6, color, 16);
}

// 맨 아래 안내. 연결이 끊겼으면 앞에 그 말을 붙인다
static String arrivalHint() {
  String a = gRouteN > 1 ? T("A: 다음 구간", "A: NEXT ROUTE") : T("A: 새로 받기", "A: REFRESH");
  return gTripKept ? T("연결 끊김 · ", "OFFLINE · ") + a : a;
}

// 버스 곧 도착: 노란 화면, 큰 남은 분
static void arrivalDrawSoon(const TripCar &c, int min) {
  fillRect(0, 0, SCR_W, SCR_H, C_YEL);
  drawTag(T("도착", "ARRIVAL"));
  arrivalDrawOld(C_NIGHT);
  fillCircle(120, 112, 62, C_WHITE);
  fillCircle(120, 112, 56, 0xFFF8E1);
  drawBigNum(String(min < 1 ? 0 : min), 120, 82, 26, 46, 7, C_NIGHT);
  textCenter(T("분 뒤 도착", "MIN LEFT"), 136, C_NIGHT, 16);
  textCenter(T("지금 나가요!", "LEAVE NOW!"), 194, C_NIGHT, 24);
  int bw = textWidth(routeRest(c), 16);
  String b = c.kind == 'B' ? c.name : c.line;
  int total = (textWidth(b, 16) + 16 < 44 ? 44 : textWidth(b, 16) + 16) + 8 + bw;
  int x = (SCR_W - total) / 2;
  int w = routeBadge(x, 228, c);
  text(routeRest(c), x + w + 8, 231, C_NIGHT, 16);
  roundRect(20, 264, 200, 32, 16, 0xFAE7A8);
  textCenter(gRouteN > 1 ? T("A 다음 구간", "A NEXT ROUTE") : T("A 새로 받기", "A REFRESH"), 272, C_NIGHT, 16);
}

static void arrivalDraw() {
  const TripRoute &r = gRoutes[gRouteCur];
  bool ready = !(gTripLoading || (gTripAt == 0 && gTripError.length() == 0) || gTripRoute != gRouteCur);
  LeavePick p;
  if (ready && !gTripError.length()) p = leavePick();
  bool soon = ready && !gTripError.length() && p.idx >= 0 && p.spare < ARRIVAL_SOON_MIN;
  if (soon) {
    const TripCar &c = gCars[p.idx];
    arrivalDrawSoon(c, (carLeft(c) + 59) / 60);
    led(C_ORANGE);
    gArrMinDrawn = (carLeft(c) + 59) / 60;
    return;
  }

  fillRect(0, 0, SCR_W, SCR_H, C_CREAM);
  drawTag(T("도착", "ARRIVAL"));
  arrivalDrawOld(0xB45309);   // 크림 바탕에서 잘 보이는 진한 주황
  if (gTripMock && !tripIsOld()) text(T("시험용 정보", "TEST DATA"), 150, 6, C_AMBER, 16);
  if (gRouteN > 1) text(String(gRouteCur + 1) + "/" + String(gRouteN), 110, 6, C_MUTED, 16);

  // 구간 이름표 (가운데 둥근 칩)
  String chip = r.label + T(" · 걸어서 ", " · WALK ") + String(r.walk) + T("분", "M");
  int cw = textWidth(chip, 16) + 24;
  if (cw > 224) cw = 224;
  roundRect((SCR_W - cw) / 2, 28, cw, 24, 12, 0xE4EADF);
  textCenter(chip, 32, C_NIGHT, 16);

  if (!ready) {
    if (netPaused()) {
      textCenter(T("녹음 중이에요", "RECORDING"), 120, C_MUTED, 24);
      textCenter(T("녹음이 끝나면 받아요", "WILL LOAD AFTER REC"), 160, C_MUTED, 16);
    } else {
      textCenter(T("불러오는 중...", "LOADING..."), 130, C_MUTED, 24);
    }
    gArrMinDrawn = -2;
    return;
  }
  if (gTripError.length()) {
    if (gTripMissing.length()) {   // "6502번" / "아직 없음"
      // 큰 글꼴에는 프로그램 글에 쓴 한글만 있어서, 한글 노선 이름은 작은 글씨로 쓴다
      bool big = gRoutes[gRouteCur].type != "subway" && isAscii(gRoutes[gRouteCur].keys[0]);
      textCenter(gTripMissing, big ? 100 : 106, C_NIGHT, big ? 24 : 16);
      textCenter(gTripError, 136, C_ORANGE, 24);
    } else {
      textCenter(gTripError, 120, C_ORANGE, 24);
      if (gTripNoServer) {   // 어느 서버를 찾아갔는지: "zegan-alerts.서버이름" 에서 서버 이름만
        String host = zeganUrl();
        textCenter(host.substring(host.indexOf('.') + 1), 150, C_MUTED, 16);
      }
    }
    textCenter(tripPlace(r), 176, C_NIGHT, 16);   // 엉뚱한 곳을 보고 있지 않은지 알 수 있게
    textCenter(gRouteN > 1 ? T("A: 다음 구간", "A: NEXT ROUTE") : T("A: 다시 받기", "A: TRY AGAIN"), 268, C_MUTED, 16);
    led(0x000000);
    gArrMinDrawn = -2;
    return;
  }

  // 나갈 시각 (시간을 알면 큰 시각, 모르면 큰 남은 분)
  bool guess = p.idx >= 0 && gCars[p.idx].stops > 0;   // 몇 역 전인지만 알아서 어림한 시각
  textCenter(guess ? T("나갈 시각 (어림)", "LEAVE AT (ABOUT)") : T("나갈 시각", "LEAVE AT"), 62, C_MUTED, 16);
  int now = nowMinOfDay();
  if (p.idx < 0) {
    textCenter(leaveText(p), 100, C_ORANGE, 24);
  } else if (now >= 0) {
    drawBigNum(hhmm(now + p.spare), 120, 84, 24, 44, 7, C_NIGHT);
  } else {
    drawBigNum(String(p.spare), 120, 84, 24, 44, 7, C_NIGHT);
  }
  textCenter(p.idx < 0 ? String(leaveMood(p)) : String(p.spare) + T("분 남았어요 · ", " MIN · ") + leaveMood(p), 138, C_NIGHT, 16);
  // 남은 여유 막대 (15분 = 가득)
  int spare = p.idx < 0 ? 0 : (p.spare > 15 ? 15 : p.spare);
  roundRect(20, 162, 200, 8, 4, C_LINE);
  if (spare > 0) roundRect(20, 162, 200 * spare / 15 < 8 ? 8 : 200 * spare / 15, 8, 4, C_YEL);

  // 다음 차 (최대 2대)
  roundRect(14, 184, 212, 112, 16, C_LINE);
  roundRect(15, 185, 210, 110, 15, C_WHITE);
  int y = 196;
  for (int i = 0; i < gCarN && i < 2; i++) {
    const TripCar &c = gCars[i];
    int w = routeBadge(28, y, c);
    int l = carLeft(c);
    bool stops = l > 30 && c.stops > 0;   // 몇 분인지 몰라 "4역 전"으로 보여 줄 차. 글이 길어서 작은 글씨로 쓴다
    String mm = l <= 30 ? String(T("곧", "NOW")) : stops ? String(c.stops) + (c.kind == 'B' ? T("곳 전", " STOPS") : T("역 전", " STOPS")) : String((l + 59) / 60) + T("분", "M");
    int mx = 212 - textWidth(mm, stops ? 16 : 24);
    String rest = routeRest(c);
    while (rest.length() && 28 + w + 8 + textWidth(rest, 16) > mx - 4) {   // 행선지가 길면 뒤 글자를 뺀다 (겹치지 않게)
      int cut = rest.length() - 1;
      while (cut > 0 && ((unsigned char)rest[cut] & 0xC0) == 0x80) cut--;
      rest = rest.substring(0, cut);
    }
    text(rest, 28 + w + 8, y + 3, C_NIGHT, 16);
    text(mm, mx, stops ? y + 3 : y - 2, i == p.idx ? C_NIGHT : C_MUTED, stops ? 16 : 24);
    if (i == 0 && gCarN > 1) fillRect(28, y + 32, 184, 1, 0xF0EBDC);
    y += 40;
  }
  textCenter(arrivalHint(), 274, C_MUTED, 16);
  led(0x000000);
  gArrMinDrawn = p.idx >= 0 ? (carLeft(gCars[p.idx]) + 59) / 60 : -1;
}

static bool gArrPaused = false;   // 녹음 중이라 받기를 쉬는 중인가 (안내 글을 한 번만 다시 그리려고)

static bool arrivalTick() {
  bool stale = gTripAt == 0 || (gTripNoWifi && gWifiOk) || gTripRoute != gRouteCur || millis() - gTripAt >= (unsigned long)ARRIVAL_REFRESH_MIN * 60000UL;
  // 녹음 중이면 새로 받지 않는다. 받아 둔 정보가 있으면 그대로 보여 주고, 없으면 "녹음이 끝나면 받아요"
  if (netPaused()) {
    if (!gArrPaused) { gArrPaused = true; return true; }
    if (gTripLoading || gTripAt == 0 || gTripRoute != gRouteCur) return false;
  } else {
    gArrPaused = false;
    // 도착 화면에 있으면 ARRIVAL_REFRESH_MIN 분마다 새로 받는다 (녹음이 막 끝났으면 바로)
    if (stale) {
      tripFetch();
      return true;
    }
  }
  if (gTripError.length() || gCarN == 0) return false;
  LeavePick p = leavePick();
  if (p.idx < 0) return gArrMinDrawn != -1;
  int left = carLeft(gCars[p.idx]);
  // 1분 단위가 바뀔 때만 다시 그린다
  return (left + 59) / 60 != gArrMinDrawn;
}

// 도착 화면에 들어올 때, 받은 지 30초가 넘었으면 새로 받는다
static void arrivalEnter() {
  if (gRouteN == 0) tripSetup();
  if (gTripAt == 0 || gTripRoute != gRouteCur || millis() - gTripAt > 30000) { gTripAt = 0; gTripLoading = true; }
}

// A = 다음 구간 (하나뿐이면 새로 받기)
static void arrivalActionA() {
  if (gRouteN > 1) gRouteCur = (gRouteCur + 1) % gRouteN;
  gTripLoading = true;
  gTripAt = 0;   // 다음 tick 에서 바로 받는다
}
