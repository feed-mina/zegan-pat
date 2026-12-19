// 화면 3 · 도착과 나갈 시각 (만드는 순서 4번 + zegan-alerts 기능)
// 고른 구간의 탈 노선만, 가장 빠른 차 3대와 "몇 시에 나가면 되는지"를 보여 준다.
// 곧 나가야 하면 주황 불. A = 다음 구간 (구간이 하나면 새로 받기)
// 받아 오기·계산은 pet_trip.h 에 있다.
#pragma once

static int gArrMinDrawn = -2;

static void arrivalDraw() {
  drawTag(T("도착", "ARRIVAL"));
  if (gTripMock) text(T("시험용 정보", "TEST DATA"), 150, 6, C_AMBER, 16);
  const TripRoute &r = gRoutes[gRouteCur];
  text(r.label, 8, 30, C_WHITE, 16);
  String walk = T("걸어서 " + String(r.walk) + "분", "WALK " + String(r.walk) + "M");
  text(walk, SCR_W - 8 - textWidth(walk), 30, C_GREY, 16);
  if (gRouteN > 1) text(String(gRouteCur + 1) + "/" + String(gRouteN), 110, 6, C_GREY, 16);

  if (gTripLoading || (gTripAt == 0 && gTripError.length() == 0) || gTripRoute != gRouteCur) {
    textCenter(T("불러오는 중...", "LOADING..."), 130, C_GREY, 24);
    gArrMinDrawn = -2;
    return;
  }
  if (gTripError.length()) {
    textCenter(gTripError, 120, C_AMBER, 24);
    textCenter(T("A: 다시 받기", "A: TRY AGAIN"), 268, C_GREY, 16);
    led(0x000000);
    gArrMinDrawn = -2;
    return;
  }

  LeavePick p = leavePick();
  int firstIdx = p.idx >= 0 ? p.idx : 0;
  const TripCar &first = gCars[firstIdx];
  int left = carLeft(first);
  int min = (left + 59) / 60;
  textCenter(carLabel(first), 62, C_GREY, 16);
  String big = left <= 30 ? String(T("곧 도착", "NOW")) : String(min) + T("분", " MIN");
  bool soon = p.idx >= 0 && p.spare < ARRIVAL_SOON_MIN;
  textCenter(big, 92, soon ? C_ORANGE : C_WHITE, 24);
  textCenter(big, 93, soon ? C_ORANGE : C_WHITE, 24);

  // 그다음 차 (최대 2대)
  int y = 132;
  for (int i = 0; i < gCarN && y <= 152; i++) {
    if (i == firstIdx) continue;
    int l = carLeft(gCars[i]);
    textCenter(carLabel(gCars[i]) + "  " + String((l + 59) / 60) + T("분", " MIN"), y, C_GREY, 16);
    y += 20;
  }

  fillRect(20, 180, 200, 1, 0x3A3F48);
  textCenter(leaveText(p), 194, soon ? C_ORANGE : C_GREEN, 24);
  textCenter(leaveMood(p), 228, C_GREY, 16);
  textCenter(gRouteN > 1 ? T("A: 다음 구간", "A: NEXT ROUTE") : T("A: 새로 받기", "A: REFRESH"), 268, C_GREY, 16);
  led(soon ? C_ORANGE : 0x000000);
  gArrMinDrawn = min;
}

static bool arrivalTick() {
  // 도착 화면에 있으면 ARRIVAL_REFRESH_MIN 분마다 새로 받는다
  if (gTripAt == 0 || gTripRoute != gRouteCur || millis() - gTripAt >= (unsigned long)ARRIVAL_REFRESH_MIN * 60000UL) {
    tripFetch();
    return true;
  }
  if (gTripError.length() || gCarN == 0) return false;
  LeavePick p = leavePick();
  int left = carLeft(gCars[p.idx >= 0 ? p.idx : 0]);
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
