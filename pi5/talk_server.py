"""K10 AI 펫 · 라즈베리파이5 대화 서버 (만드는 순서 6번)

K10이 녹음한 목소리(WAV)를 POST /talk 로 받으면
  1) 받아쓰기 (faster-whisper, 파이 안에서 돈다)
  2) 클로드에게 물어 짧은 대답 받기 (Anthropic API)
  3) 대답을 목소리로 만들기 (edge-tts → ffmpeg 로 K10이 틀 수 있는 WAV)
를 하고, 그 WAV 파일을 그대로 돌려준다. K10은 받은 파일을 메모리 카드에 저장해 스피커로 튼다.

처음 한 번:  ./setup.sh                    (필요한 것 설치 + .env 만들기)
실행:        ./run.sh   또는  python3 talk_server.py   (설정은 같은 폴더의 .env)
혼자 점검:   ./run.sh --selftest          (K10 없이 목소리 → 받아쓰기 → 클로드 → 목소리를 한 바퀴 돌려 본다)
확인:        브라우저에서 http://파이주소:8080/health
켤 때마다 자동으로: ./install-service.sh
"""

from __future__ import annotations

import asyncio
import json
import os
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

HERE = Path(__file__).resolve().parent


def load_env(path: Path) -> None:
    """같은 폴더의 .env 파일을 읽어 환경 변수로 넣는다 (이미 있는 값은 건드리지 않는다)."""
    if not path.exists():
        return
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if not line or line.startswith("#") or "=" not in line:
            continue
        key, value = line.split("=", 1)
        os.environ.setdefault(key.strip(), value.strip().strip('"').strip("'"))


load_env(HERE / ".env")

PORT = int(os.environ.get("PORT", "8080"))
PET_TOKEN = os.environ.get("PET_TOKEN", "")
CLAUDE_MODEL = os.environ.get("CLAUDE_MODEL", "claude-haiku-5-5")
WHISPER_MODEL = os.environ.get("WHISPER_MODEL", "base")
TTS_VOICE = os.environ.get("TTS_VOICE", "ko-KR-SunHiNeural")
MAX_TURNS = int(os.environ.get("MAX_TURNS", "20"))   # 이만큼 주고받으면 대화를 새로 시작한다
MAX_UPLOAD = 2 * 1024 * 1024                          # K10 녹음 5초는 이보다 훨씬 작다

SYSTEM_PROMPT = (
    "너는 책상 위 작은 AI 펫이다. 주인은 민아다. "
    "대답은 스피커로 소리 내어 읽힌다. 그래서 한국어 존댓말로 한두 문장, 80자 안쪽으로 짧게 말한다. "
    "목록, 기호, 이모지, 영어 약어는 쓰지 않는다. 잘 못 알아들었으면 한 번 더 말해 달라고 짧게 부탁한다."
)

_whisper = None
_whisper_lock = threading.Lock()
_history: list[dict] = []
_history_lock = threading.Lock()
_client = None


def log(msg: str) -> None:
    print(time.strftime("%H:%M:%S"), msg, flush=True)


def whisper():
    """받아쓰기 모델은 처음 한 번만 불러온다 (처음에는 내려받느라 시간이 걸린다)."""
    global _whisper
    with _whisper_lock:
        if _whisper is None:
            from faster_whisper import WhisperModel
            log(f"받아쓰기 모델 불러오는 중: {WHISPER_MODEL}")
            _whisper = WhisperModel(WHISPER_MODEL, device="cpu", compute_type="int8")
        return _whisper


def claude():
    global _client
    if _client is None:
        import anthropic
        # 열쇠는 ANTHROPIC_API_KEY 환경 변수 또는 `ant auth login` 으로 저장한 로그인에서 읽는다.
        _client = anthropic.Anthropic()
    return _client


def transcribe(wav_path: str) -> str:
    segments, _info = whisper().transcribe(wav_path, language="ko", beam_size=1, vad_filter=True)
    return "".join(s.text for s in segments).strip()


def ask_claude(text: str) -> str:
    import anthropic

    with _history_lock:
        if len(_history) >= MAX_TURNS * 2:
            _history.clear()
        _history.append({"role": "user", "content": text})
        try:
            response = claude().messages.create(
                model=CLAUDE_MODEL,
                max_tokens=1024,
                output_config={"effort": "low"},
                system=SYSTEM_PROMPT,
                messages=_history,
            )
        except anthropic.AuthenticationError:
            _history.pop()
            return "클로드 열쇠가 맞지 않아요. 파이 설정을 확인해 주세요."
        except anthropic.RateLimitError:
            _history.pop()
            return "지금은 요청이 많아요. 잠시 뒤에 다시 말해 주세요."
        except anthropic.APIStatusError as e:
            _history.pop()
            log(f"클로드 오류 {e.status_code}")
            return "클로드에게 묻다가 문제가 생겼어요."
        except anthropic.APIConnectionError:
            _history.pop()
            return "인터넷 연결을 확인해 주세요."

        if response.stop_reason == "refusal":
            _history.pop()
            return "그건 제가 대답하기 어려워요."

        # 다음 대화에 이어 쓰도록 대답 전체(생각 블록 포함)를 그대로 기록한다
        _history.append({"role": "assistant", "content": response.content})
        answer = "".join(b.text for b in response.content if b.type == "text").strip()
        return answer or "음, 다시 한 번 말해 주세요."


def speak_to_wav(text: str, out_wav: str) -> None:
    """대답 글을 목소리 WAV로. K10은 2채널(스테레오) WAV만 제대로 튼다."""
    import edge_tts

    with tempfile.NamedTemporaryFile(suffix=".mp3", delete=False) as tmp:
        mp3 = tmp.name
    try:
        asyncio.run(edge_tts.Communicate(text, TTS_VOICE).save(mp3))
        subprocess.run(
            ["ffmpeg", "-y", "-loglevel", "error", "-i", mp3,
             "-ar", "16000", "-ac", "2", "-sample_fmt", "s16", out_wav],
            check=True,
        )
    finally:
        Path(mp3).unlink(missing_ok=True)


def my_address() -> str:
    """같은 와이파이의 다른 기기가 이 파이를 찾아올 주소 (못 알아내면 빈 글자)."""
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.connect(("10.255.255.255", 1))   # 실제로 보내지는 않는다. 어느 랜카드로 나가는지만 알아낸다
        return s.getsockname()[0]
    except OSError:
        return ""
    finally:
        s.close()


def selftest() -> int:
    """K10 없이 한 바퀴 돌려 본다. 단계마다 [통과] / [실패] 를 찍는다. 목소리 내용은 찍지만 열쇠는 찍지 않는다."""
    failed = 0

    def step(name: str, fn):
        nonlocal failed
        started = time.time()
        try:
            detail = fn()
            print(f"[통과] {name} ({time.time() - started:.1f}초){' · ' + detail if detail else ''}", flush=True)
            return True
        except Exception as e:  # 점검이라 어떤 문제든 잡아서 보여 준다
            failed += 1
            print(f"[실패] {name}: {type(e).__name__}: {e}", flush=True)
            return False

    def check_ffmpeg():
        if not shutil.which("ffmpeg"):
            raise RuntimeError("ffmpeg 이 없습니다. ./setup.sh 를 다시 돌리세요")
        return ""

    def check_token():
        if not PET_TOKEN:
            raise RuntimeError(".env 의 PET_TOKEN 이 비어 있습니다")
        return "PET_TOKEN 있음"

    with tempfile.TemporaryDirectory() as tmpdir:
        q_wav = os.path.join(tmpdir, "q.wav")
        a_wav = os.path.join(tmpdir, "a.wav")
        heard = {"text": ""}
        answer = {"text": ""}

        def make_question():
            speak_to_wav("안녕, 너는 누구야?", q_wav)
            return f"{os.path.getsize(q_wav)} 바이트"

        def hear():
            heard["text"] = transcribe(q_wav)
            if not heard["text"]:
                raise RuntimeError("아무 말도 받아쓰지 못했습니다")
            return f"들은 말: {heard['text']}"

        def think():
            answer["text"] = ask_claude(heard["text"] or "안녕, 너는 누구야?")
            if "열쇠" in answer["text"] or "문제가 생겼" in answer["text"] or "인터넷" in answer["text"]:
                raise RuntimeError(answer["text"])
            return f"대답: {answer['text']}"

        def say():
            speak_to_wav(answer["text"] or "안녕하세요", a_wav)
            return f"{os.path.getsize(a_wav)} 바이트 (K10이 받을 소리 파일)"

        step("1 설정 (.env)", check_token)
        step("2 소리 변환 프로그램 (ffmpeg)", check_ffmpeg)
        step("3 목소리 만들기 (인터넷 필요)", make_question)
        step("4 받아쓰기 (처음에는 모델을 내려받아 오래 걸림)", hear)
        step("5 클로드에게 묻기 (클로드 열쇠 필요)", think)
        step("6 대답을 목소리로", say)

    addr = my_address()
    print("")
    if failed:
        print(f"{failed}단계가 실패했습니다. 위의 [실패] 줄을 보세요.")
    else:
        print("모두 통과했습니다. 이제 ./run.sh 로 켜 두고 K10에서 A를 눌러 말해 보세요.")
    if addr:
        print(f'K10 secrets.h 에 적을 주소:  #define PI_URL "http://{addr}:{PORT}"')
    return 1 if failed else 0


class Handler(BaseHTTPRequestHandler):
    server_version = "K10PetTalk/1.0"

    def _send(self, code: int, body: bytes, ctype: str) -> None:
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def _json(self, code: int, obj: dict) -> None:
        self._send(code, json.dumps(obj, ensure_ascii=False).encode("utf-8"), "application/json; charset=utf-8")

    def do_GET(self):  # noqa: N802
        if self.path == "/health":
            self._json(200, {"ok": True, "model": CLAUDE_MODEL, "token_set": bool(PET_TOKEN), "whisper_ready": _whisper is not None})
        else:
            self._json(404, {"error": "not_found"})

    def do_POST(self):  # noqa: N802
        if self.path != "/talk":
            return self._json(404, {"error": "not_found"})
        if not PET_TOKEN or self.headers.get("X-Pet-Token", "") != PET_TOKEN:
            return self._json(401, {"error": "wrong_token"})
        length = int(self.headers.get("Content-Length", "0"))
        if length <= 44 or length > MAX_UPLOAD:
            return self._json(400, {"error": "bad_size"})
        audio = self.rfile.read(length)

        with tempfile.TemporaryDirectory() as tmpdir:
            in_wav = os.path.join(tmpdir, "in.wav")
            out_wav = os.path.join(tmpdir, "out.wav")
            Path(in_wav).write_bytes(audio)
            started = time.time()
            try:
                heard = transcribe(in_wav)
            except Exception as e:  # 받아쓰기 실패해도 펫이 말은 하게 한다
                log(f"받아쓰기 실패: {e}")
                heard = ""
            answer = ask_claude(heard) if heard else "잘 못 들었어요. 다시 말해 주세요."
            log(f"들은 말: {heard!r} → 대답: {answer!r}")
            try:
                speak_to_wav(answer, out_wav)
            except Exception as e:
                log(f"목소리 만들기 실패: {e}")
                return self._json(500, {"error": "tts_failed"})
            body = Path(out_wav).read_bytes()
            log(f"보냄 {len(body)} 바이트, {time.time() - started:.1f}초 걸림")
            self._send(200, body, "audio/wav")

    def log_message(self, fmt, *args):  # 기본 접속 기록은 끈다 (목소리 내용은 위 log 로만)
        pass


def main() -> int:
    if not PET_TOKEN:
        print("PET_TOKEN 이 비어 있습니다. .env.example 을 .env 로 복사해 채워 주세요.", file=sys.stderr)
        return 1
    if "--selftest" in sys.argv:
        return selftest()
    log(f"대화 서버 시작: 포트 {PORT}, 모델 {CLAUDE_MODEL}")
    addr = my_address()
    if addr:
        log(f'K10 secrets.h 에 적을 주소:  #define PI_URL "http://{addr}:{PORT}"')
        log(f"다른 기기 브라우저에서 확인:  http://{addr}:{PORT}/health")
    else:
        log("이 파이의 주소를 알아내지 못했습니다. 와이파이에 붙어 있는지 보세요 (hostname -I).")
    # 받아쓰기 모델을 미리 불러 둔다. 안 그러면 첫 대화가 K10이 기다리는 60초를 넘길 수 있다.
    def preload():
        try:
            whisper()
            log("받아쓰기 준비 끝")
        except Exception as e:  # 못 불러와도 서버는 켜 둔다. 첫 대화 때 다시 시도한다
            log(f"받아쓰기 모델을 미리 불러오지 못했습니다: {type(e).__name__}: {e}")

    threading.Thread(target=preload, daemon=True).start()
    ThreadingHTTPServer(("0.0.0.0", PORT), Handler).serve_forever()
    return 0


if __name__ == "__main__":
    sys.exit(main())
