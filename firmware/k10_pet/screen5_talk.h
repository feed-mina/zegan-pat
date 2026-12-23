// 화면 5 · 대화 (만드는 순서 6번)
// A를 누르면 TALK_SECONDS 초 동안 듣고(파란 불), 그 소리를 PI_URL 서버로 보낸다(보라 불).
//   재간이 집(server/): 받아쓰기 → 헤르메스 대답 → 목소리. 오래 걸릴 수 있어서 번호표를 받아 기다린다.
//   라즈베리파이(pi5/): 받아쓰기 → 클로드 대답 → 목소리. 한 번에 돌려준다.
// 대답은 K10 스피커로 읽고(초록 불), 서버가 글도 보내 주면 화면에 띄운다.
// K10 공식 기능은 녹음·재생을 카드를 거쳐서만 하므로 메모리 카드가 있어야 한다.
#pragma once

enum TalkState { TALK_IDLE = 0, TALK_LISTEN, TALK_THINK, TALK_SPEAK, TALK_ERROR };
static TalkState gTalk = TALK_IDLE;
static String gTalkError = "";
static bool gTalkShowUrl = false;        // 서버에 못 닿았을 때 주소도 보여 준다
static unsigned long gTalkSpeakUntil = 0;

static const char *TALK_IN_K10  = "S:/talk_in.wav";
static const char *TALK_IN_SD   = "/talk_in.wav";
static const char *TALK_OUT_K10 = "S:/talk_out.wav";
static const char *TALK_OUT_SD  = "/talk_out.wav";

static String gTalkAnswer = "";          // 서버가 글로도 보내 준 대답 (화면에 보여 준다)
static int lyrWrap(const String &src, String out[], int maxOut);   // screen6_lyrics.h 에 있다: 긴 글을 화면 폭에 맞게 나눈다

static void talkDrawAnswer(int y) {
  String rows[7];
  int n = lyrWrap(gTalkAnswer, rows, 7);
  for (int i = 0; i < n; i++) textCenter(rows[i], y + i * 24, C_WHITE, 16);
}

static void talkDraw() {
  drawTag(T("대화", "TALK"));
  switch (gTalk) {
    case TALK_LISTEN:
      for (int i = 0; i < 5; i++) fillRect(70 + i * 22, 100 + (i % 2) * 15, 12, 50 - (i % 2) * 30, C_BLUE);
      textCenter(String(T("듣고 있어요 ", "LISTENING ")) + String(TALK_SECONDS) + T("초", "s"), 180, C_WHITE, 16);
      break;
    case TALK_THINK:
      textCenter(T("생각하는 중...", "THINKING..."), 120, C_PURPLE, 24);
      textCenter(T("조금 걸릴 수 있어요", "THIS MAY TAKE A WHILE"), 170, C_GREY, 16);
      break;
    case TALK_SPEAK:
      if (gTalkAnswer.length()) talkDrawAnswer(70);
      else textCenter(T("말하는 중", "SPEAKING"), 120, C_GREEN, 24);
      break;
    case TALK_ERROR: {
      String rows[3];
      int n = lyrWrap(gTalkError, rows, 3);
      for (int i = 0; i < n; i++) textCenter(rows[i], 110 + i * 24, C_AMBER, 16);
      if (gTalkShowUrl) {        // 서버에 못 닿았을 때: 어느 주소로 갔는지 보여 준다 (secrets.h 의 PI_URL)
        textCenter(T("찾아간 주소", "TRIED"), 176, C_GREY, 16);
        n = lyrWrap(String(PI_URL), rows, 3);
        for (int i = 0; i < n; i++) textCenter(rows[i], 198 + i * 20, C_WHITE, 16);
      }
      textCenter(T("A: 다시 말하기", "A: TRY AGAIN"), 268, C_GREY, 16);
      break;
    }
    default:
      if (!gSdOk) {
        textCenter(T("메모리 카드가 필요해요", "NEED MEMORY CARD"), 130, C_AMBER, 16);
      } else if (gTalkAnswer.length()) {   // 다 말한 뒤에도 대답을 남겨 둔다
        talkDrawAnswer(70);
        textCenter(T("A: 또 말하기", "A: TALK AGAIN"), 268, C_GREY, 16);
      } else {
        textCenter(T("A를 누르고", "PRESS A"), 100, C_WHITE, 24);
        textCenter(T("말해 보세요", "AND TALK"), 135, C_WHITE, 24);
        textCenter(String(TALK_SECONDS) + T("초 동안 들어요", " SECONDS"), 190, C_GREY, 16);
      }
  }
}

static void talkShow(TalkState s, uint32_t ledColor) {
  gTalk = s;
  led(ledColor);
  clearScreen(); talkDraw(); showCanvas();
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

// ---------------------------------------------------------------------
// 재간이 집(server/) 또는 라즈베리파이(pi5/)에 말 걸기. https 주소면 보안 연결로 간다.
// ---------------------------------------------------------------------
static bool homeSet() { return String(PI_URL).startsWith("http") && String(PI_URL).indexOf("라즈베리파이") < 0; }

static void homeBegin(HTTPClient &http, WiFiClientSecure &safe, const String &path, int timeoutMs) {
  String url = String(PI_URL) + path;
  if (url.startsWith("https:")) {
    safe.setInsecure();   // 다른 서버 요청과 같은 방식. 내 서버 주소만 쓴다
    safe.setHandshakeTimeout(15);
    http.begin(safe, url);
  } else {
    http.begin(url);
  }
  http.setConnectTimeout(10000);
  http.setTimeout(timeoutMs);
  http.addHeader("X-Pet-Token", PET_TOKEN);
}

// 카드에 있는 파일을 보낸다. 돌려주는 값 = 서버 대답 번호 (200, 202, 401 …, 음수 = 못 닿음, 0 = 파일 없음)
static int homeSendFile(HTTPClient &http, WiFiClientSecure &safe, const String &path, const char *sdPath, const char *type) {
  File in = SD.open(sdPath, FILE_READ);
  if (!in) return 0;
  homeBegin(http, safe, path, 60000);
  http.addHeader("Content-Type", type);
  int code = http.sendRequest("POST", &in, in.size());
  in.close();
  return code;
}

// "%EC%95%88" → 글자
static String urlDecode(const String &s) {
  String out;
  const char *p = s.c_str();
  auto hex = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
  while (*p) {
    if (*p == '%' && p[1] && p[2] && hex(p[1]) >= 0 && hex(p[2]) >= 0) { out += (char)(hex(p[1]) * 16 + hex(p[2])); p += 3; }
    else out += *p++;
  }
  return out;
}

// 목소리 파일이 온 대답을 카드에 담고, 글로 온 대답도 챙긴다
static bool talkTakeReply(HTTPClient &http) {
  gTalkAnswer = urlDecode(http.header("X-Answer"));
  return talkSaveReply(http);
}

static void talkFailCode(int code) {
  gTalkShowUrl = code < 0 || code == 404;
  talkFail(code == 401 ? String(T("암호(PET_TOKEN)가 달라요", "WRONG TOKEN")) : code == 429 ? String(T("아직 앞의 말을 생각하고 있어요", "STILL BUSY"))
           : gTalkShowUrl ? String(T("서버를 못 찾았어요. 주소가 맞나요?", "SERVER NOT FOUND")) : String(T("서버 오류 ", "SERVER ERROR ")) + String(code));
}

// A = 누르고 말하기
static void talkActionA() {
  if (!gSdOk || gTalk == TALK_LISTEN || gTalk == TALK_THINK || gTalk == TALK_SPEAK) return;
  gTalkShowUrl = false;
  gTalkAnswer = "";
  if (recBusy()) { talkFail(T("녹음부터 멈춰 주세요", "STOP RECORDING FIRST")); return; }   // 마이크와 카드를 녹음기가 쓰는 중
  if (!homeSet()) { talkFail(T("secrets.h 에 서버 주소가 없어요", "SET PI_URL FIRST")); return; }
  if (!gWifiOk && !wifiConnect()) { talkFail(T("와이파이가 없어요", "NO WIFI")); return; }

  // 1) 듣기
  talkShow(TALK_LISTEN, C_BLUE);
  music.recordSaveToTFCard(TALK_IN_K10, TALK_SECONDS);

  // 2) 서버에 보내기
  talkShow(TALK_THINK, C_PURPLE);
  netWaitAsk();   // 뒤에서 노래를 묻는 중이면 끝나기를 기다린다 (보안 연결이 겹치지 않게)
  static const char *KEEP[] = { "X-Answer" };
  bool ok = false;
  String job = "";
  int code;
  {
    WiFiClientSecure safe;
    HTTPClient http;
    http.collectHeaders(KEEP, 1);
    code = homeSendFile(http, safe, "/talk", TALK_IN_SD, "audio/wav");
    if (code == 200) ok = talkTakeReply(http);          // 파이: 한 번에 대답이 온다
    if (code == 202) {                                  // 재간이 집: 번호표를 준다
      JsonDocument doc;
      String body = http.getString();
      if (!deserializeJson(doc, body.c_str(), body.length())) job = (const char *)(doc["id"] | "");
    }
    http.end();
  }
  if (code == 0) { talkFail(T("녹음이 안 됐어요", "NO RECORDING")); return; }

  // 번호표로 대답을 기다린다. 서버가 20초씩 붙잡고 있다가 알려 준다. 잠깐 끊긴 것은 세 번까지 봐준다
  unsigned long t0 = millis();
  int miss = 0;
  while (code == 202 && job.length() && millis() - t0 < 170000UL) {
    WiFiClientSecure safe;
    HTTPClient http;
    http.collectHeaders(KEEP, 1);
    homeBegin(http, safe, "/talk/" + job + "?wait=20", 40000);
    int got = http.GET();
    if (got == 200) { code = 200; ok = talkTakeReply(http); }
    else if (got < 0) { if (++miss >= 3) code = got; else delay(1000); }
    else code = got;
    http.end();
  }
  if (code == 202) { talkFail(T("대답이 너무 늦어요. 다시 말해 주세요", "TOO SLOW, TRY AGAIN")); return; }
  if (code != 200) { talkFailCode(code); return; }
  if (!ok) { talkFail(T("대답을 받다가 끊겼어요", "REPLY BROKEN")); return; }

  // 3) 말하기. 서버는 16000Hz 2채널 16비트 소리를 보내므로 1초 = 64000바이트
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
