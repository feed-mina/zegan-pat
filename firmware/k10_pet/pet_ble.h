// 블루투스 시험 (2026-12-20)
// 밖에서는 와이파이 대신 폰 앱과 블루투스로 이어 쓰려고 한다. 그 전에 "블루투스를 켜도 기억 공간이 버티나"부터 본다.
// 여기서는 블루투스를 켜고 BLE_NAME 이름으로 신호만 내보낸다. 폰이 붙으면 "남은 기억 공간" 한 줄을 읽을 수 있다.
// 아직 폰 앱과 주고받는 기능은 없다. 시험 방법은 README 의 "블루투스 시험" 을 본다.
//   config.h USE_BLE 0 (기본) = 이 파일은 아무 일도 하지 않는다. 프로그램은 전과 똑같다.
//   config.h USE_BLE 1         = 켤 때 블루투스를 켠다.
// 쓰는 것: ESP32 보드 묶음에 들어 있는 블루투스 부품(BLEDevice). 따로 깔 것은 없다.
// 실물 K10 에서는 아직 돌려 보지 않았다. 올리기에서 BLEDevice.h 를 못 찾는다고 나오면 K10 보드 묶음이 블루투스를 빼 둔 것이다.
#pragma once

#ifndef USE_BLE
#define USE_BLE 0
#endif
#ifndef BLE_NAME
#define BLE_NAME "Jaegan"
#endif
#ifndef BLE_MIN_HEAP_K
#define BLE_MIN_HEAP_K 90
#endif

// 0 = 꺼짐 · 1 = 신호 내보내는 중 (폰이 아직 안 붙음) · 2 = 폰이 붙음
static int gBleState = 0;
static int bleState() { return gBleState; }

#if USE_BLE
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>

// 재간이만 쓰는 번호 (다른 기기와 겹치지 않게 만든 긴 번호)
static const char *BLE_SVC_UUID  = "7a656761-6e00-4b31-9a67-6a616567616e";   // 묶음
static const char *BLE_STAT_UUID = "7a656761-6e01-4b31-9a67-6a616567616e";   // 읽기: 남은 기억 공간 한 줄

static BLECharacteristic *gBleStat = nullptr;
static volatile bool gBlePhone = false;   // 폰이 붙어 있나 (블루투스 쪽에서 바꾸고, 본 프로그램이 읽는다)
static unsigned long gBleStatAt = 0;

// 폰이 붙고 떨어질 때 블루투스 쪽에서 부른다. 여기서는 표시만 바꾸고, 나머지 일은 bleTick 이 한다.
class PetBleEvents : public BLEServerCallbacks {
  void onConnect(BLEServer *server) { (void)server; gBlePhone = true; }
  void onDisconnect(BLEServer *server) { (void)server; gBlePhone = false; }
};

// 폰이 읽어 갈 한 줄을 새로 쓴다. 예: "heap=112k big=64k low=98k scr=0 up=35s"
//   heap = 지금 남은 기억 공간 · big = 한 번에 빌릴 수 있는 가장 큰 덩어리 · low = 켠 뒤 가장 적게 남았던 때 · scr = 화면 번호 · up = 켠 지 몇 초
static void bleWriteStatus(int scr) {
  if (!gBleStat) return;
  char buf[80];
  snprintf(buf, sizeof(buf), "heap=%uk big=%uk low=%uk scr=%d up=%lus",
           (unsigned)(ESP.getFreeHeap() / 1024), (unsigned)(ESP.getMaxAllocHeap() / 1024),
           (unsigned)(ESP.getMinFreeHeap() / 1024), scr, millis() / 1000);
  gBleStat->setValue((uint8_t *)buf, strlen(buf));
}

// 켤 때 한 번. 남은 기억 공간이 BLE_MIN_HEAP_K 보다 적으면 켜지 않는다 (켜다가 판이 꺼지는 것을 막으려고).
static void bleSetup() {
  unsigned before = (unsigned)(ESP.getFreeHeap() / 1024);
  if (before < BLE_MIN_HEAP_K) {
    Serial.printf("[ble] skipped: heap %uk < %dk (BLE_MIN_HEAP_K)\n", before, (int)BLE_MIN_HEAP_K);
    return;
  }
  unsigned long t0 = millis();
  BLEDevice::init(BLE_NAME);
  if (!BLEDevice::getInitialized()) { Serial.println("[ble] failed to start"); return; }
  BLEServer *server = BLEDevice::createServer();
  server->setCallbacks(new PetBleEvents());
  BLEService *svc = server->createService(BLEUUID(BLE_SVC_UUID));
  gBleStat = svc->createCharacteristic(BLEUUID(BLE_STAT_UUID), BLECharacteristic::PROPERTY_READ);
  bleWriteStatus(-1);
  svc->start();
  BLEAdvertising *adv = BLEDevice::getAdvertising();
  adv->addServiceUUID(BLEUUID(BLE_SVC_UUID));
  adv->setScanResponse(true);   // 이름은 두 번째 신호에 실어 보낸다
  BLEDevice::startAdvertising();
  gBleState = 1;
  unsigned after = (unsigned)(ESP.getFreeHeap() / 1024);
  // 이 줄이 시험의 핵심: 블루투스를 켜는 데 기억 공간을 얼마나 썼나
  Serial.printf("[ble] on as \"%s\" · heap %uk -> %uk (used %dk) · %lums\n", BLE_NAME, before, after, (int)before - (int)after, millis() - t0);
}

// 본 프로그램이 돌 때마다 부른다. 폰이 붙고 떨어진 것을 기록하고, 10초마다 읽기용 한 줄을 새로 쓴다.
static void bleTick(int scr) {
  if (gBleState == 0) return;
  bool phone = gBlePhone;
  if (phone != (gBleState == 2)) {
    gBleState = phone ? 2 : 1;
    Serial.printf("[ble] phone %s · heap %uk\n", phone ? "connected" : "left", (unsigned)(ESP.getFreeHeap() / 1024));
    if (!phone) BLEDevice::startAdvertising();   // 폰이 떨어지면 다시 신호를 내보낸다
    bleWriteStatus(scr);
    gBleStatAt = millis();
    return;
  }
  if (millis() - gBleStatAt >= 10000) {
    gBleStatAt = millis();
    bleWriteStatus(scr);
  }
}

#else   // USE_BLE 0: 아무 일도 하지 않는다

static void bleSetup() {}
static void bleTick(int scr) { (void)scr; }

#endif
