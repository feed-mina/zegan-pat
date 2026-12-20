// 화면 5 · 클로드 대화 (만드는 순서 6번)
// A를 누르면 TALK_SECONDS 초 동안 듣고(파란 불), 그 소리를 라즈베리파이5로 보낸다(보라 불).
// 파이가 받아쓰기 → 클로드 대답 → 목소리 파일로 만들어 돌려주면, K10 스피커로 읽어 준다(초록 불).
// K10 공식 기능은 녹음·재생을 카드를 거쳐서만 하므로 메모리 카드가 있어야 한다.
#pragma once

enum TalkState { TALK_IDLE = 0, TALK_LISTEN, TALK_THINK, TALK_SPEAK, TALK_ERROR };
static TalkState gTalk = TALK_IDLE;
static String gTalkError = "";
static unsigned long gTalkSpeakUntil = 0;

static const char *TALK_IN_K10  = "S:/talk_in.wav";
static const char *TALK_IN_SD   = "/talk_in.wav";
static const char *TALK_OUT_K10 = "S:/talk_out.wav";
static const char *TALK_OUT_SD  = "/talk_out.wav";

static void talkDraw() {
  drawTag("TALK");
  switch (gTalk) {
    case TALK_LISTEN:
      for (int i = 0; i < 5; i++) fillRect(70 + i * 22, 100 + (i % 2) * 15, 12, 50 - (i % 2) * 30, C_BLUE);
      textCenter("LISTENING " + String(TALK_SECONDS) + "s", 180, C_WHITE, 24);
      break;
    case TALK_THINK:
      textCenter("THINKING...", 120, C_PURPLE, 24);
      textCenter("RASPBERRY PI 5 IS ANSWERING", 170, C_GREY, 16);
      break;
    case TALK_SPEAK:
      textCenter("SPEAKING", 120, C_GREEN, 24);
      break;
    case TALK_ERROR:
      textCenter(gTalkError, 120, C_AMBER, 24);
      if (gTalkError.startsWith("PI ")) {        // 파이에 못 닿았을 때: 어느 주소로 갔는지 보여 준다 (secrets.h 의 PI_URL)
        textCenter(T("찾아간 주소", "TRIED"), 166, C_GREY, 16);
        textCenter(String(PI_URL), 188, C_WHITE, 16);
      }
      textCenter("A: TRY AGAIN", 268, C_GREY, 16);
      break;
    default:
      if (!gSdOk) {
        textCenter("NEED MEMORY CARD", 110, C_AMBER, 24);
        textCenter("TALKING USES THE CARD", 160, C_GREY, 16);
      } else {
        textCenter("PRESS A", 100, C_WHITE, 24);
        textCenter("AND TALK", 135, C_WHITE, 24);
        textCenter("I LISTEN " + String(TALK_SECONDS) + " SECONDS", 190, C_GREY, 16);
      }
  }
}

static void talkShow(TalkState s, uint32_t ledColor) {
  gTalk = s;
  led(ledColor);
  clearScreen(); talkDraw(); k10.canvas->updateCanvas();
}

static void talkFail(const String &why) {
  gTalkError = why;
  talkShow(TALK_ERROR, 0x000000);
}

// 파이가 돌려준 목소리 파일을 카드에 받는다
static bool talkSaveReply(HTTPClient &http) {
  if (SD.exists(TALK_OUT_SD)) SD.remove(TALK_OUT_SD);
  File out = SD.open(TALK_OUT_SD, FILE_WRITE);
  if (!out) return false;
  int expected = http.getSize();
  WiFiClient *stream = http.getStreamPtr();
  uint8_t buf[1024];
  int got = 0;
  unsigned long last = millis();
  while ((expected < 0 || got < expected) && millis() - last < 15000) {
    size_t n = stream->available();
    if (n) {
      int len = stream->readBytes(buf, min(n, sizeof(buf)));
      out.write(buf, len);
      got += len;
      last = millis();
    } else if (!stream->connected() && expected < 0) {
      break;
    } else {
      delay(5);
    }
  }
  out.close();
  return got > 44 && (expected < 0 || got == expected);
}

// A = 누르고 말하기
static void talkActionA() {
  if (!gSdOk || gTalk == TALK_LISTEN || gTalk == TALK_THINK || gTalk == TALK_SPEAK) return;
  if (recBusy()) { talkFail("STOP RECORDING FIRST"); return; }   // 마이크와 카드를 녹음기가 쓰는 중
  if (!gWifiOk && !wifiConnect()) { talkFail("NO WIFI"); return; }

  // 1) 듣기
  talkShow(TALK_LISTEN, C_BLUE);
  music.recordSaveToTFCard(TALK_IN_K10, TALK_SECONDS);

  // 2) 파이에 보내기
  talkShow(TALK_THINK, C_PURPLE);
  File in = SD.open(TALK_IN_SD, FILE_READ);
  if (!in) { talkFail("NO RECORDING"); return; }
  HTTPClient http;
  http.begin(String(PI_URL) + "/talk");
  http.setTimeout(60000);
  http.addHeader("Content-Type", "audio/wav");
  http.addHeader("X-Pet-Token", PET_TOKEN);
  int code = http.sendRequest("POST", &in, in.size());
  in.close();
  if (code != 200) {
    http.end();
    talkFail(code == 401 ? "WRONG TOKEN" : code < 0 ? "PI NOT FOUND" : "PI ERROR " + String(code));
    return;
  }
  bool ok = talkSaveReply(http);
  http.end();
  if (!ok) { talkFail("REPLY BROKEN"); return; }

  // 3) 말하기. 파이는 16000Hz 2채널 16비트 소리를 보내므로 1초 = 64000바이트
  File o = SD.open(TALK_OUT_SD, FILE_READ);
  unsigned long ms = o ? (unsigned long)((o.size() - 44) / 64) : 3000;
  if (o) o.close();
  talkShow(TALK_SPEAK, C_GREEN);
  music.playTFCardAudio(TALK_OUT_K10);
  gTalkSpeakUntil = millis() + ms + 300;
}

static bool talkTick() {
  if (gTalk == TALK_SPEAK && millis() >= gTalkSpeakUntil) {
    gTalk = TALK_IDLE;
    led(0x000000);
    return true;
  }
  return false;
}
