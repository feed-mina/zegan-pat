"""K10 AI 펫 · 라즈베리파이5 대화 서버 (만드는 순서 6번)

K10이 녹음한 목소리(WAV)를 POST /talk 로 받으면
  1) 받아쓰기 (faster-whisper, 파이 안에서 돈다)
  2) 클로드에게 물어 짧은 대답 받기 (Anthropic API)
  3) 대답을 목소리로 만들기 (edge-tts → ffmpeg 로 K10이 틀 수 있는 WAV)
를 하고, 그 WAV 파일을 그대로 돌려준다. K10은 받은 파일을 메모리 카드에 저장해 스피커로 튼다.

실행:  python3 talk_server.py      (설정은 같은 폴더의 .env)
확인:  브라우저에서 http://파이주소:8080/health
"""

from __future__ import annotations

import asyncio
import json
import os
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
            self._json(200, {"ok": True, "model": CLAUDE_MODEL, "token_set": bool(PET_TOKEN)})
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
    log(f"대화 서버 시작: 포트 {PORT}, 모델 {CLAUDE_MODEL}")
    ThreadingHTTPServer(("0.0.0.0", PORT), Handler).serve_forever()
    return 0


if __name__ == "__main__":
    sys.exit(main())
