// 알람 (재간이 가이드 4단계)
//   config.h 의 ALARMS 에 적은 시각이 되면 어느 화면에 있든 알람 화면으로 간다.
//   A = 끄기 (표정 화면으로, 재간이가 "알람 껐어!") · B = ALARM_SNOOZE_MIN 분 뒤에 다시
//   ALARM_RING_SEC 초 동안 2초마다 울리고, 그 뒤에는 불빛만. 5분 동안 아무것도 안 누르면 표정 화면으로.
//   시간을 알아야 해서 와이파이로 시간을 맞춘 뒤(2단계부터)에만 울린다.
//   앱(zegan-alerts)에서 알람을 정하는 기능은 서버 작업이 필요해서 아직 없다.
#pragma once

struct Alarm {
  int min = -1;          // 하루 중 분 (07:30 = 450)
  uint8_t days = 0x7F;   // 1<<0 = 일요일 … 1<<6 = 토요일
  String label;
};

static const int MAX_ALARMS = 6;
static Alarm gAlarms[MAX_ALARMS];
static int gAlarmN = 0;
static int gAlarmFiredDay[MAX_ALARMS];    // 오늘(1년 중 날) 이미 울렸나
static int gAlarmCheckedMin = -1;

static bool gAlarmRinging = false;
static int gAlarmIdx = -1;                // 지금 울리는 알람 (-1 = 테스트 예시)
static unsigned long gAlarmStart = 0, gAlarmBeepAt = 0;
static unsigned long gSnoozeAt = 0;       // 0 = 다시 울릴 알람 없음
static int gSnoozeIdx = -1;
static bool gAlarmPending = false;        // 본 프로그램이 알람 화면으로 데려가야 함

// "07:30|12345|일어날 시간;22:30|0123456|약 먹기" 읽기
static void alarmSetup() {
  gAlarmN = 0;
  String all = ALARMS;
  int start = 0;
  while (start < (int)all.length() && gAlarmN < MAX_ALARMS) {
    int end = all.indexOf(';', start);
    if (end < 0) end = all.length();
    String one = all.substring(start, end);
    start = end + 1;
    one.trim();
    if (one.length() < 5) continue;
    int p1 = one.indexOf('|');
    int p2 = p1 >= 0 ? one.indexOf('|', p1 + 1) : -1;
    String hm = p1 >= 0 ? one.substring(0, p1) : one;
    hm.trim();
    Alarm a;
    a.min = hhmmToMin(hm.c_str());
    if (a.min < 0) { Serial.printf("[alarm] skip: %s\n", one.c_str()); continue; }
    if (p1 >= 0) {
      String d = p2 >= 0 ? one.substring(p1 + 1, p2) : one.substring(p1 + 1);
      d.trim();
      if (d.length()) {
        a.days = 0;
        for (unsigned i = 0; i < d.length(); i++) {
          char c = d[i];
          if (c >= '0' && c <= '7') a.days |= 1 << ((c - '0') % 7);
        }
      }
    }
    a.label = p2 >= 0 ? one.substring(p2 + 1) : String(T("알람", "ALARM"));
    a.label.trim();
    if (!a.label.length()) a.label = T("알람", "ALARM");
    gAlarmFiredDay[gAlarmN] = -1;
    gAlarms[gAlarmN++] = a;
    Serial.printf("[alarm] %s %s\n", hhmm(a.min).c_str(), a.label.c_str());
  }
}

// 다음에 울릴 알람 ("07:30 일어날 시간"). 없으면 "없음"
static String alarmNextText() {
  if (gAlarmN == 0) return T("없음", "NONE");
  int now = nowMinOfDay();
  int best = -1, bestGap = 99999;
  for (int i = 0; i < gAlarmN; i++) {
    int gap = now < 0 ? gAlarms[i].min : (gAlarms[i].min - now + 1440) % 1440;
    if (gap < bestGap) { bestGap = gap; best = i; }
  }
  return hhmm(gAlarms[best].min);
}

static void alarmRing(int idx) {
  gAlarmRinging = true;
  gAlarmIdx = idx;
  gAlarmStart = millis();
  gAlarmBeepAt = 0;
  gAlarmPending = true;
  Serial.printf("[alarm] ring %d\n", idx);
}

// 어느 화면에 있든 1초마다: 정한 시각이 되었나, 5분 뒤 다시가 되었나
static unsigned long gAlarmTickAt = 0;
static void alarmBackgroundTick() {
  unsigned long now = millis();
  if (now - gAlarmTickAt < 1000) return;
  gAlarmTickAt = now;
  if (gAlarmRinging) return;
  if (gSnoozeAt && now >= gSnoozeAt) { gSnoozeAt = 0; alarmRing(gSnoozeIdx); return; }
  if (gAlarmN == 0 || gFakeClockMin >= 0) return;
  struct tm t;
  if (!getLocalTime(&t, 0)) return;
  int m = t.tm_hour * 60 + t.tm_min;
  if (m == gAlarmCheckedMin) return;
  gAlarmCheckedMin = m;
  for (int i = 0; i < gAlarmN; i++) {
    const Alarm &a = gAlarms[i];
    if (a.min != m || !(a.days & (1 << t.tm_wday)) || gAlarmFiredDay[i] == t.tm_yday) continue;
    gAlarmFiredDay[i] = t.tm_yday;
    alarmRing(i);
    return;
  }
}

static bool alarmTakePending() {
  if (!gAlarmPending) return false;
  gAlarmPending = false;
  return true;
}

// ---------------------------------------------------------------------
// 알람 화면 (딥그린 바탕, 노란 종)
// ---------------------------------------------------------------------
static void drawBell(int cx, int cy, uint32_t c) {
  fillCircle(cx, cy - 4, 14, c);                 // 종 머리
  fillRect(cx - 14, cy - 4, 28, 16, c);          // 종 몸
  roundRect(cx - 20, cy + 10, 40, 6, 3, c);      // 종 아래 테두리
  fillCircle(cx, cy + 20, 4, c);                 // 추
  fillCircle(cx, cy - 20, 3, c);                 // 고리
}

static void alarmDraw() {
  fillRect(0, 0, SCR_W, SCR_H, C_NIGHT);
  int m = gAlarmIdx >= 0 && gAlarmIdx < gAlarmN ? gAlarms[gAlarmIdx].min : nowMinOfDay();
  String label = gAlarmIdx >= 0 && gAlarmIdx < gAlarmN ? gAlarms[gAlarmIdx].label : String(T("일어날 시간", "WAKE UP"));
  int now = nowMinOfDay();
  if (now >= 0) text(hhmm(now), 14, 6, C_CREAM, 16);
  fillCircle(120, 100, 64, 0x1F4A40);
  fillCircle(120, 100, 52, 0x24524A);
  fillCircle(120, 100, 40, C_YEL);
  drawBell(120, 98, C_NIGHT);
  if (m >= 0) drawBigNum(hhmm(m), 120, 168, 26, 46, 7, C_CREAM);
  textCenter(label + "!", 226, C_YEL, 24);
  bool ringing = millis() - gAlarmStart < (unsigned long)ALARM_RING_SEC * 1000UL;
  roundRect(20, 268, 96, 34, 17, 0x24524A);
  textCenterAt(T("A 끄기", "A OFF"), 68, 277, C_CREAM, 16);
  roundRect(124, 268, 96, 34, 17, 0x24524A);
  textCenterAt(T("B ", "B ") + String(ALARM_SNOOZE_MIN) + T("분 뒤", " MIN"), 172, 277, C_CREAM, 16);
  if (!ringing) textCenter(T("소리 멈춤 · 불빛만", "SOUND STOPPED"), 254, C_SAGE, 16);
}

// 알람 화면에 있는 동안: 2초마다 울리고 불빛 깜빡. 끝나면 true (표정 화면으로)
static bool gAlarmLedOn = false;
static bool alarmTick(bool &redraw) {
  unsigned long now = millis();
  unsigned long t = now - gAlarmStart;
  redraw = false;
  if (t >= 5UL * 60000UL) { gAlarmRinging = false; led(0x000000); return true; }
  bool ringing = t < (unsigned long)ALARM_RING_SEC * 1000UL;
  if (now - gAlarmBeepAt >= 1000) {
    gAlarmBeepAt = now;
    gAlarmLedOn = !gAlarmLedOn;
    led(gAlarmLedOn ? C_YEL : 0x000000);
    if (ringing && gAlarmLedOn) { alarmBeep(1047); alarmBeep(1319); }
    if (!ringing && t < (unsigned long)ALARM_RING_SEC * 1000UL + 1100) redraw = true;   // "소리 멈춤" 한 번 그리기
  }
  return false;
}

static void alarmOff() {
  gAlarmRinging = false;
  gSnoozeAt = 0;
  led(0x000000);
}

static void alarmSnooze() {
  gAlarmRinging = false;
  gSnoozeIdx = gAlarmIdx;
  gSnoozeAt = millis() + (unsigned long)ALARM_SNOOZE_MIN * 60000UL;
  led(0x000000);
  Serial.printf("[alarm] snooze %d min\n", ALARM_SNOOZE_MIN);
}
