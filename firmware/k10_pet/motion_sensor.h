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

// ---------------------------------------------------------------------
// 소리 (박수·큰 소리). 마이크 값의 크기만 재고 버린다. 녹음하지 않는다.
// 0.02초마다 읽어 0.1초 동안 가장 큰 값을 보고, 평소 크기보다 확 크면 "큰 소리"
// ---------------------------------------------------------------------
static unsigned long gSoundReadAt = 0, gSoundWinAt = 0, gSoundHitAt = 0;
static int gSoundPeak = 0;
static float gSoundBase = 0;

static bool soundTick(unsigned long now) {
#if SOUND_REACT
  if (now - gSoundReadAt < 20) return false;
  gSoundReadAt = now;
  int v = k10.readMICData();
  if (v < 0) v = -v;
  if (v > gSoundPeak) gSoundPeak = v;
  if (now - gSoundWinAt < 100) return false;
  gSoundWinAt = now;
  int peak = gSoundPeak;
  gSoundPeak = 0;
#if SOUND_DEBUG
  static unsigned long dbgAt = 0;
  static int dbgMax = 0;
  if (peak > dbgMax) dbgMax = peak;
  if (now - dbgAt >= 500) { dbgAt = now; Serial.printf("[sound] %d (base %.0f)\n", dbgMax, gSoundBase); dbgMax = 0; }
#endif
  bool own = now - gLastBeepAt < 1200;                  // 내 소리는 무시
  bool hit = !own && peak > SOUND_LEVEL && peak > gSoundBase * 3 && now - gSoundHitAt > 6000;
  if (!own) gSoundBase = gSoundBase * 0.95f + peak * 0.05f;   // 평소 크기를 천천히 따라감
  if (hit) { gSoundHitAt = now; Serial.printf("[sound] hit %d\n", peak); }
  return hit;
#else
  (void)now;
  return false;
#endif
}
