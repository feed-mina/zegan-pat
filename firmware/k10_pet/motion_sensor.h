// 흔들기와 자세 (가이드 2판 3단계)
// 0.1초마다 가속도 센서를 읽는다. K10 값은 1000 = 중력 1배로 보여서 1000으로 나눠 쓴다 (실측 확인 필요).
// 가만히 둬도 중력이 1배 걸리므로, 세 방향 힘을 합친 크기에서 1을 뺀 값을 "순수 흔들림"으로 본다.
#pragma once

enum Posture { POSTURE_NORMAL = 0, POSTURE_UPSIDE_DOWN, POSTURE_LYING_FLAT };
enum ShakeKind { SHAKE_NONE = 0, SHAKE_HARD, SHAKE_LULLED };

static const unsigned long SENSOR_POLL_MS = 100;
static const unsigned long POSTURE_HOLD_MS = 1000;
static const unsigned long GENTLE_RESET_MS = 1500;
static const unsigned long SHAKE_COOLDOWN_MS = 2000;

static Posture gPosture = POSTURE_NORMAL;          // 1초 넘게 유지돼서 인정된 자세
static Posture gPendingPosture = POSTURE_NORMAL;   // 지금 막 읽힌 자세
static unsigned long gPostureStartAt = 0;
static unsigned long gSensorReadAt = 0;
static int gGentleCount = 0;
static unsigned long gGentleAt = 0, gHardAt = 0;
static float gShakePower = 0;

static ShakeKind checkShake(float x, float y, float z, unsigned long now) {
  gShakePower = fabsf(sqrtf(x * x + y * y + z * z) - 1.0f);

  if (gShakePower >= HARD_SHAKE_G) {
    gGentleCount = 0;
    if (gHardAt == 0 || now - gHardAt >= SHAKE_COOLDOWN_MS) {
      gHardAt = now;
      return SHAKE_HARD;
    }
    return SHAKE_NONE;
  }

  if (gShakePower >= GENTLE_SHAKE_MIN && gShakePower <= GENTLE_SHAKE_MAX) {
    if (now - gGentleAt > GENTLE_RESET_MS) gGentleCount = 0;
    gGentleCount++;
    gGentleAt = now;
    if (gGentleCount >= GENTLE_SHAKE_COUNT) {
      gGentleCount = 0;
      return SHAKE_LULLED;
    }
  } else if (now - gGentleAt > GENTLE_RESET_MS) {
    gGentleCount = 0;
  }
  return SHAKE_NONE;
}

static Posture rawPosture(float x, float y, float z) {
  (void)x;
  // 기준값이 음수면 "그보다 작을 때", 양수면 "그보다 클 때" 뒤집힘
  if (UPSIDE_DOWN_Y < 0 ? y < UPSIDE_DOWN_Y : y > UPSIDE_DOWN_Y) return POSTURE_UPSIDE_DOWN;
  if (fabsf(z) > LYING_FLAT_Z) return POSTURE_LYING_FLAT;
  return POSTURE_NORMAL;
}

// 0.1초가 안 지났으면 아무것도 안 하고 false.
// 읽었으면 shake 에 흔들림 종류를 넣고, 자세가 새로 인정되면 postureChanged = true.
// 흔들림이 있으면 이번 차례 자세 판단은 건너뛴다.
static bool motionPoll(ShakeKind &shake, bool &postureChanged) {
  shake = SHAKE_NONE;
  postureChanged = false;
  unsigned long now = millis();
  if (now - gSensorReadAt < SENSOR_POLL_MS) return false;
  gSensorReadAt = now;

  float x = k10.getAccelerometerX() / 1000.0f;
  float y = k10.getAccelerometerY() / 1000.0f;
  float z = k10.getAccelerometerZ() / 1000.0f;

#if MOTION_DEBUG
  static unsigned long dbgAt = 0;
  if (now - dbgAt >= 500) {
    dbgAt = now;
    Serial.printf("[motion] x %.2f  y %.2f  z %.2f  shake %.2f\n", x, y, z, gShakePower);
  }
#endif

  shake = checkShake(x, y, z, now);
  if (shake != SHAKE_NONE) return true;

  Posture raw = rawPosture(x, y, z);
  if (raw != gPendingPosture) {
    gPendingPosture = raw;
    gPostureStartAt = now;
    return true;
  }
  if (gPendingPosture != gPosture && now - gPostureStartAt >= POSTURE_HOLD_MS) {
    gPosture = gPendingPosture;
    postureChanged = true;
    Serial.printf("[motion] posture %d\n", (int)gPosture);
  }
  return true;
}
