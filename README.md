# zegan-pat · K10 AI 펫

> **최종 목표:** K10 하나에 화면 6개를 넣고, 버튼 2개로 넘기며, 배터리와 케이스로 들고 다니는 AI 펫을 만든다.

이 저장소는 Me 저장소의 [K10 AI 펫 통합 가이드 (2026-12-19)](https://github.com/feed-mina/Me/blob/main/docs/2026-12-19/k10-ai-pet-guide/README.md) 순서대로 만든 프로그램이다. 가이드의 "도우미 + 나" 단계(1~7번)에서 판에 넣을 프로그램이 여기 들어 있다.

**지금 할 일 하나:** C타입 선으로 K10을 PC에 꽂아 화면이 켜지는지 본다(0번). 켜지면 아래 "1번 표정 화면"으로 간다.

## 버튼 쓰는 법

| 버튼 | 자리 (화면을 보고 들었을 때) | 하는 일 |
|---|---|---|
| **B** | 오른쪽 옆면 아래쪽 | 짧게 = 다음 화면 · 1초 길게 = 표정 화면으로 |
| **A** | 오른쪽 옆면 위쪽 | 지금 화면의 일 |
| RST | 뒷면 위쪽 구석 | 멈췄을 때 처음부터 다시 켜기 |

## 화면 6개

| 번호 | 화면 | A를 누르면 | 불빛 | 필요한 것 |
|---|---|---|---|---|
| 1 | 표정 | 쓰다듬기 (웃으며 소리) | 쓰다듬기 분홍, 놀람 노랑 | 없음 |
| 2 | 시계·방 날씨 | 화면 밝기 바꾸기 | 없음 | 집 와이파이 |
| 3 | 도착 | 지금 새로 받기 | 곧 도착이면 주황 | 와이파이, Zegan 서버 |
| 4 | 녹음기 | 정해진 초만큼 녹음 | 녹음 중 빨강 | 마이크로SD 카드 |
| 5 | 클로드 대화 | 누르고 말하기 | 듣는 중 파랑, 생각 보라, 대답 초록 | 라즈베리파이5, 마이크로SD 카드 |
| 6 | 가사 큐브 | 멈춤 / 다시 재생 | 없음 | 투명 큐브 (위에 올리기) |

표정 화면은 버튼 말고도 반응한다. 흔들면 놀라고, 방이 어두우면 졸고, 카메라를 켰으면 얼굴이 보일 때 반긴다.

## 저장소에 든 것

| 자리 | 무엇 |
|---|---|
| `firmware/k10_pet/` | K10에 넣는 프로그램 (Arduino IDE로 연다) |
| `firmware/k10_pet/config.h` | **바꿀 숫자를 모은 곳.** 몇 번 단계인지, 카드가 있는지, 도착 받을 역 |
| `firmware/k10_pet/secrets.example.h` | 와이파이·암호 예시. 복사해서 `secrets.h` 로 만든다 |
| `pi5/` | 라즈베리파이5에서 돌리는 클로드 대화 서버 (5번 화면용) |
| `docs/battery.md` | 8번 배터리 달기 |
| `docs/case.md` | 9번 케이스에 넣기 |

## 만드는 순서 체크리스트

한 단계가 끝나야 다음으로 간다. "나"는 손으로 하는 일, "도우미 + 나"는 이 저장소 프로그램을 판에 넣고 눌러 보는 일이다.

- [ ] **0. C타입 선으로 켜 보기** · 나 · 끝: 화면에 처음 프로그램이 뜨고 PWR 불이 켜짐
- [ ] **처음 한 번: Arduino IDE 준비** · 나 · 아래 "Arduino IDE 준비" 그대로
- [ ] **1. 표정 화면** · `BUILD_STEP 1` · 끝: 눈·입이 움직이고, 흔들면 놀람, 손으로 가리면 졸림
- [ ] **2. 시계·방 날씨 화면** · `secrets.h` 만들기 + `BUILD_STEP 2` · 끝: 시간과 온도가 뜸
- [ ] **3. B 버튼으로 넘기기** · `BUILD_STEP 3` · 끝: B를 누를 때마다 아래 점이 한 칸씩 이동
- [ ] **4. 도착 화면** · `BUILD_STEP 4` + 도착 설정 · 끝: Zegan 정보(몇 분 뒤 도착)가 뜸
- [ ] **메모리 카드가 있나?** 있으면 `HAS_SD_CARD 1` 로 바꾸고 5번, 없으면 5번을 건너뛴다
- [ ] **5. 녹음기 화면** · `BUILD_STEP 5` · 끝: 카드에 `rec_001.wav` 파일이 생김
- [ ] **6. 클로드 대화 화면** · 파이 서버 켜기 + `BUILD_STEP 6` · 끝: 라즈베리파이5가 대답
- [ ] **7. 가사 큐브 화면** · `BUILD_STEP 7` · 끝: 큰 글자가 바뀜
- [ ] **8. 배터리 달기** · 나 · [docs/battery.md](docs/battery.md) · 끝: 선 없이 켜짐
- [ ] **9. 케이스에 넣기** · 나 · [docs/case.md](docs/case.md) · 끝: 들고 나감

숫자를 바꾼 뒤에는 매번 Arduino IDE의 올리기(→)를 다시 누른다.

## Arduino IDE 준비 (처음 한 번)

1. Arduino IDE를 깐다.
2. File → Preferences → 추가 보드 주소 칸에 아래 주소를 넣는다.
   ```
   https://downloadcd.dfrobot.com.cn/UNIHIKER/package_unihiker_index.json
   ```
3. Tools → Board → Boards Manager 에서 `unihiker` 를 찾아 설치한다.
4. Tools → Manage Libraries 에서 `ArduinoJson` (Benoit Blanchon) 을 설치한다. 도착 화면이 쓴다.
5. `firmware/k10_pet/k10_pet.ino` 를 연다. 같은 폴더의 다른 파일들이 탭으로 함께 열린다.
6. Tools 메뉴에서
   - Board: **UNIHIKER K10**
   - USB CDC On Boot: **Enabled** (시리얼 모니터에 기록이 보이게)
   - Model: **None** (음성 인식 모델을 다시 쓰지 않게)
   - Port: K10을 꽂았을 때 새로 생긴 COM 번호
7. 올리기(→)를 누른다. 올리기가 안 되면 흰색 작은 버튼(BOOT)을 누른 채 RST를 눌렀다 떼고 다시 올린다.

## 단계별로 바꿀 곳

### 2번부터: 와이파이

`firmware/k10_pet/secrets.example.h` 를 복사해 같은 폴더에 `secrets.h` 로 저장하고, 와이파이 이름과 비밀번호를 적는다. 2.4GHz 와이파이여야 한다. `secrets.h` 는 깃허브에 올라가지 않는다.

### 4번: 도착 화면

`config.h` 의 도착 부분을 고친다.

```c
#define ARRIVAL_TYPE    "subway"   // subway(전철) · gbus(경기 버스) · sbus(서울 버스)
#define ARRIVAL_ID      "강남"      // 전철: 역 이름 / 경기 버스: 정류소 ID / 서울 버스: 정류소 번호 5자리
#define ARRIVAL_LABEL   "TO HOME"  // 화면 위 이름 (영어·숫자)
```

Zegan 서버에 `LIVE_PASSCODE` 를 정해 두었다면 `secrets.h` 의 `ZEGAN_PASS` 에 같은 값을 적는다. 화면 오른쪽 위에 `TEST DATA` 가 보이면 서버에 도착 정보 열쇠가 없어 가상 정보가 온 것이다.

### 6번: 라즈베리파이5 대화 서버

파이에서 한 번만:

```bash
sudo apt install -y ffmpeg python3-venv
cd zegan-pat/pi5
python3 -m venv .venv && . .venv/bin/activate
pip install -r requirements.txt
cp .env.example .env && nano .env      # PET_TOKEN 에 아무 긴 글자를 정해 적는다
ant auth login                          # 또는 .env 의 ANTHROPIC_API_KEY 에 클로드 열쇠
```

켜기:

```bash
cd zegan-pat/pi5 && . .venv/bin/activate && python3 talk_server.py
```

- 다른 기기 브라우저에서 `http://파이주소:8080/health` 를 열어 `"ok": true` 가 보이면 서버가 켜진 것이다. 파이 주소는 파이에서 `hostname -I` 로 본다.
- K10의 `secrets.h` 에 `PI_URL` 은 `http://파이주소:8080`, `PET_TOKEN` 은 `.env` 와 같은 값을 적는다.
- 처음 대화할 때 받아쓰기 모델을 내려받느라 시간이 걸린다.
- 대답은 클로드가 한두 문장 한국어로 하고, 파이가 목소리 파일로 만들어 K10 스피커로 튼다.

## 가이드와 다르게 된 점

공식 기능을 확인하면서 가이드대로 되지 않는 곳이 있었다. 대신 이렇게 했다.

- **화면 글자는 영어·숫자만 보인다.** K10 기본 글꼴이 영어·중국어용이라 한글이 안 보인다. 그래서 화면 글은 영어로 썼다. 클로드 대답은 한국어 목소리로 들린다.
- **녹음기 A는 "시작 / 멈춤"이 아니라 "정해진 초만큼 녹음"이다.** 공식 녹음 기능이 몇 초를 정해 녹음하는 방식뿐이다. `config.h` 의 `RECORD_SECONDS` 로 길이를 바꾼다.
- **클로드 대화도 메모리 카드가 있어야 한다.** 공식 기능은 녹음과 소리 재생을 카드를 거쳐서만 한다. 카드가 없으면 대화 화면에 "NEED MEMORY CARD" 가 뜬다.
- **화면 밝기는 색을 어둡게 해서 흉내 낸다.** 화면 빛 세기를 바꾸는 공식 기능을 찾지 못했다.
- **가사 큐브의 "큰 글자"는 가장 큰 기본 글꼴(24)을 굵게 찍은 것이다.** 노래 박자에 맞추기는 나중 단계(폰이 글자를 보내야 함)라 넣지 않았다.
- **카메라로 얼굴 반기기는 처음에 꺼 두었다.** `config.h` 의 `USE_CAMERA_FACE` 를 1로 바꿔 시험한다.

## 확인하지 못한 것

- **실제 K10에 넣어 돌려 보지 않았다.** K10 보드 묶음을 이 작업 환경에서 내려받을 수 없어, 공식 예제의 함수 모양을 본뜬 가짜 머리 파일로 문법만 검사했다(1~7단계 × 카드 있음/없음 × 카메라 켬/끔, 모두 통과).
- 흔들림·밝기 기준값(`SHAKE_STRENGTH`, `DARK_LUX`)은 어림값이다. 시리얼 모니터 값을 보고 맞춰야 할 수 있다.
- 메모리 카드를 여는 방법(`SD.begin(21)`)은 다른 사람들의 K10 예제를 따랐고, 공식 문서에는 없다.
- 카메라 영상을 화면에 띄우지 않은 채로 얼굴 찾기가 되는지.
- 녹음 파일 형식이 파이 받아쓰기에 바로 맞는지, 파이가 만든 소리(16000Hz 2채널)가 K10에서 빠르거나 깨지지 않고 나오는지.
- 파이 서버는 받아쓰기·클로드·목소리 부분을 가짜로 바꿔 주고받기만 시험했다. 실제 열쇠와 파이에서는 돌려 보지 않았다.
- 도착 화면이 받는 값의 모양은 zegan-alerts 저장소 코드를 읽고 맞췄다. 실제 서버에서 받아 보지 않았다.
- 흰색 작은 버튼의 이름(BOOT로 보임), 카메라 위 노란 동그라미의 정체, A·B의 앞뒤 위치는 가이드에서도 미확인이다.

## 출처

- K10 공식 Arduino 함수 목록과 예제: https://github.com/UNIHIKER/unihiker-docs (`docs/K10/CodeReference/CodeReference_arduinoide.md`, `docs/K10/Examples/examples_arduinoide.md`)
- K10 Arduino IDE 설정: 같은 저장소 `docs/K10/GettingStarted/gettingstarted_arduinoide.md`
- 도착 정보: https://github.com/feed-mina/zegan-alerts (`server/live-api.mjs`)
- 만드는 순서와 화면 설계: Me 저장소 `docs/2026-12-19/k10-ai-pet-guide/`
