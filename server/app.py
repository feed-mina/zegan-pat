"""재간이 집 · K10 AI 펫의 대화와 사진첩 서버 (호스팅어 같은 내 서버에서 돈다)

  대화    K10이 녹음(WAV)을 POST /talk 로 보낸다 → 받아쓰기 → 구글 무료 AI(또는 헤르메스)에게 묻기 → 목소리 WAV
          오래 걸릴 수 있어서 바로 번호를 주고(202), K10이 GET /talk/<번호> 로 대답을 받아 간다.
  비서    받아쓴 말이 내 기록을 묻는 말이면, 깃허브 기록에서 찾아 대답한다 (notes.py, 켜야 움직인다).
  통역    K10이 듣는 소리를 조금씩 POST /live 로 보내면 자막 그림을 돌려준다 (interp.py).
  사진첩  K10이 찍은 사진(JPG, 예전 프로그램은 BMP)을 POST /photo 로 보내면 JPG 로 두고, 웹 화면(/)에서 암호를 넣고 본다.
  설명    /photo?ask=1 이면 그 사진의 설명도 시작하고 번호를 준다. K10 이 GET /ask/<번호> 로 나오는 대로 받아 간다 (explain.py).

지키는 것
  - K10 요청은 PET_TOKEN, 사진첩은 GALLERY_PASS 로 따로 잠근다. 헤르메스 열쇠는 서버 안에서만 쓴다.
  - 들은 말·대답·열쇠는 기록에 남기지 않는다. 녹음과 목소리 파일은 대답을 건네면 지운다.
받아쓰기와 목소리 만들기는 pi5/talk_server.py 의 것을 그대로 쓴다.
"""

from __future__ import annotations

import datetime as dt
import hashlib
import hmac
import html
import io
import json
import os
import re
import secrets
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.request
import wave
from http.cookies import SimpleCookie
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, quote, urlsplit

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "pi5")]
import explain  # noqa: E402  (찍은 사진 바로 설명하기)
import google_talk  # noqa: E402  (구글 무료 AI 와 대화)
import interp  # noqa: E402  (실시간 통역 자막)
import notes  # noqa: E402  (내 깃허브 기록을 찾아 대답하기)
import talk_server as voice  # noqa: E402  (받아쓰기 transcribe, 목소리 speak_to_wav)

PORT = int(os.environ.get("PORT", "8080"))
PET_TOKEN = os.environ.get("PET_TOKEN", "")
GALLERY_PASS = os.environ.get("GALLERY_PASS", "")
HERMES_URL = os.environ.get("HERMES_URL", "").rstrip("/")          # 예: http://hermes-agent-gateway-1:8642
HERMES_KEY = os.environ.get("HERMES_KEY", "")
HERMES_WAIT = int(os.environ.get("HERMES_WAIT", "110"))            # 헤르메스 대답을 기다리는 시간(초)
PHOTOS = Path(os.environ.get("DATA_DIR", "/data")) / "photos"
MAX_PHOTOS = int(os.environ.get("MAX_PHOTOS", "2000"))
MAX_AUDIO, MAX_PHOTO, MAX_LIVE = 2 * 1024 * 1024, 1024 * 1024, 64 * 1024
KST = dt.timezone(dt.timedelta(hours=9))
JOB_KEEP = 300                                                      # 대답을 안 받아 가면 5분 뒤 지운다

PERSONA = (
    "너는 K10이라는 작은 기기에 사는 노랑 병아리 펫 '재간이'의 목소리다. 상대는 주인 민아다. "
    "대답은 작은 스피커로 소리 내어 읽힌다. 한국어 존댓말로 한두 문장, 80자 안쪽으로 짧게 말한다. "
    "목록, 기호, 이모지, 링크, 영어 약어는 쓰지 않는다. 지워지거나 돈이 들거나 남에게 보내지는 일은 하지 말고, "
    "텔레그램에서 확인해 달라고 말한다. 잘 못 알아들었으면 한 번 더 말해 달라고 짧게 부탁한다."
)


def log(msg: str) -> None:
    print(time.strftime("%H:%M:%S"), msg, flush=True)


def same(a: str, b: str) -> bool:
    return bool(b) and hmac.compare_digest(a.encode(), b.encode())


class Limit:
    """정해진 시간 안에 몇 번까지. 넘으면 False."""

    def __init__(self, count: int, seconds: int):
        self.count, self.seconds, self.hits, self.lock = count, seconds, {}, threading.Lock()

    def ok(self, who: str, now: float | None = None, add: bool = True) -> bool:
        now = time.monotonic() if now is None else now
        with self.lock:
            self.hits = {k: v for k, v in ((k, [t for t in v if now - t < self.seconds]) for k, v in self.hits.items()) if v}
            mine = self.hits.get(who, [])
            if len(mine) >= self.count:
                return False
            if add:
                self.hits[who] = mine + [now]
            return True


talk_limit, photo_limit, live_limit, login_fails = Limit(12, 60), Limit(40, 60), Limit(600, 60), Limit(5, 300)


# ── 헤르메스 ──
def ask_hermes(text: str) -> str:
    if not HERMES_URL or not HERMES_KEY:
        return "아직 헤르메스와 연결되지 않았어요."
    body = {"model": "hermes-agent", "stream": False, "messages": [{"role": "system", "content": PERSONA}, {"role": "user", "content": text}]}
    req = urllib.request.Request(HERMES_URL + "/v1/chat/completions", data=json.dumps(body).encode(), headers={
        "Content-Type": "application/json", "Authorization": "Bearer " + HERMES_KEY,
        "X-Hermes-Session-Id": "jaegan-" + dt.datetime.now(KST).strftime("%Y%m%d"),        # 하루 동안은 앞 이야기를 이어 간다
    })
    try:
        with urllib.request.urlopen(req, timeout=HERMES_WAIT) as res:
            got = json.load(res)
        answer = got["choices"][0]["message"]["content"]
    except urllib.error.HTTPError as e:
        log(f"헤르메스 오류 {e.code}")
        return "헤르메스 열쇠가 맞지 않아요." if e.code in (401, 403) else "헤르메스가 지금 대답하지 못했어요."
    except (TimeoutError, urllib.error.URLError) as e:
        late = isinstance(e, TimeoutError) or isinstance(getattr(e, "reason", None), TimeoutError)
        log("헤르메스 " + ("시간 초과" if late else "연결 안 됨"))
        return "생각이 너무 오래 걸려요. 조금 쉽게 물어봐 주세요." if late else "헤르메스가 꺼져 있는 것 같아요."
    except (ValueError, KeyError, IndexError, TypeError):
        log("헤르메스 대답 모양이 다름")
        return "헤르메스 대답을 알아듣지 못했어요."
    if re.match(r"\s*HTTP 40[13]\b", str(answer or "")):      # 헤르메스가 쓰는 AI 의 로그인이 풀리면 영어 오류 글이 대답으로 온다
        log("헤르메스의 AI 로그인이 풀림")
        return "헤르메스의 로그인이 풀렸어요. 다시 로그인해 주세요."
    return tidy(answer)


def talk_ai() -> str:
    """누가 대답하나: google 또는 hermes. .env 의 TALK_AI 로 정하고, 안 정하면 구글 열쇠가 있을 때 구글."""
    want = os.environ.get("TALK_AI", "").strip().lower()
    return want if want in ("google", "hermes") else "google" if os.environ.get("GEMINI_KEY") else "hermes"


def ask_ai(text: str) -> str:
    if notes.mine(text):                                    # "회의록에서 ~ 찾아줘" 처럼 내 기록을 묻는 말. 골라 둔 AI 로만 간다
        return tidy(notes.answer(text, log))
    if talk_ai() == "hermes":
        return ask_hermes(text)
    try:
        return tidy(google_talk.ask(text))
    except google_talk.Trouble as e:
        log(f"구글 대화 안 됨: {e.reason}")
        return google_talk.SAY[e.reason]


def tidy(answer: object) -> str:
    """소리로 읽기 좋게: 링크·기호를 빼고 200자 안쪽, 되도록 문장 끝에서 자른다."""
    s = re.sub(r"```.*?```", " ", str(answer or ""), flags=re.S)
    s = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", s)
    s = re.sub(r"https?://\S+", " ", s)
    s = re.sub(r"[*_`#>|~]+|^\s*[-•]\s+", " ", s, flags=re.M)
    s = re.sub(r"[\U0001F000-\U0001FAFF\u2600-\u27BF\uFE0F\u200D]", "", s)
    s = re.sub(r"\s+", " ", s).strip()
    if len(s) > 200:
        cut = s[:200]
        end = max(cut.rfind(p) for p in (". ", "? ", "! ", "요 ", "다 "))
        s = cut[: end + 1].strip() if end > 60 else cut.rstrip() + "…"
    return s or "음, 다시 한 번 말해 주세요."


def quiet_wav(path: str, seconds: float = 0.5) -> None:
    with wave.open(path, "wb") as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(16000)
        w.writeframes(b"\0" * int(16000 * seconds) * 4)


# ── 대화 일감 ──
class Job:
    def __init__(self) -> None:
        self.at, self.done, self.answer, self.wav = time.monotonic(), threading.Event(), "", b""


jobs: dict[str, Job] = {}
jobs_lock = threading.Lock()
one_at_a_time = threading.Lock()


def new_job(audio: bytes) -> str | None:
    with jobs_lock:
        now = time.monotonic()
        for k in [k for k, j in jobs.items() if now - j.at > JOB_KEEP]:
            del jobs[k]
        if sum(not j.done.is_set() for j in jobs.values()) >= 2:
            return None
        key, job = secrets.token_urlsafe(9), Job()
        jobs[key] = job
    threading.Thread(target=work, args=(job, audio), daemon=True).start()
    return key


def work(job: Job, audio: bytes) -> None:
    started, times = time.monotonic(), []
    try:
        with one_at_a_time, tempfile.TemporaryDirectory() as tmp:
            q, a = os.path.join(tmp, "q.wav"), os.path.join(tmp, "a.wav")
            Path(q).write_bytes(audio)
            heard, sorry = voice.listen(q)
            times.append(time.monotonic() - started)
            job.answer = ask_ai(heard) if heard else sorry
            times.append(time.monotonic() - started)
            try:
                voice.speak_to_wav(job.answer, a)
            except Exception as e:  # 목소리를 못 만들면 글만 보여 준다
                log(f"목소리 만들기 실패: {type(e).__name__}")
                quiet_wav(a)
            job.wav = Path(a).read_bytes()
    except Exception as e:
        log(f"대화 실패: {type(e).__name__}")
    finally:
        log("대화 " + " → ".join(f"{t:.1f}초" for t in times + [time.monotonic() - started]) + " (받아쓰기 → 대답 → 목소리)")
        job.done.set()


# ── 사진 ──
def bmp_to_jpg(data: bytes) -> bytes:
    """K10 이 만든 BMP(색 하나가 16비트)를 JPG 로. 이 파일은 머리의 「그림 시작 자리」가 12바이트 틀려서, 뒤에서부터 센다."""
    from PIL import Image

    if data[:2] != b"BM" or len(data) < 66:
        raise ValueError("not_bmp")
    w, h, bits = int.from_bytes(data[18:22], "little"), int.from_bytes(data[22:26], "little", signed=True), int.from_bytes(data[28:30], "little")
    if bits != 16 or not 1 <= w <= 800 or not 1 <= abs(h) <= 800 or len(data) < 54 + w * abs(h) * 2:
        raise ValueError("bad_bmp")
    img = Image.frombytes("RGB", (w, abs(h)), data[-w * abs(h) * 2:], "raw", "BGR;16")
    if h > 0:
        img = img.transpose(Image.Transpose.FLIP_TOP_BOTTOM)          # BMP 는 아래 줄부터 적는다
    out = io.BytesIO()
    img.save(out, "JPEG", quality=90)
    return out.getvalue()


def to_jpg(data: bytes) -> bytes:
    """K10 이 보낸 사진: 새 프로그램은 JPG 로 줄여서, 예전 프로그램은 BMP 그대로 보낸다."""
    if data[:2] != b"\xff\xd8":
        return bmp_to_jpg(data)
    from PIL import Image

    try:
        img = Image.open(io.BytesIO(data), formats=["JPEG"])
        if max(img.size) > 800:
            raise ValueError("bad_jpg")
        img.load()                                                       # 끝까지 열리나 본다 (보내다 잘린 그림은 거른다)
    except (OSError, SyntaxError):
        raise ValueError("bad_jpg") from None
    return data


NAME = re.compile(r"^\d{8}-\d{6}-[0-9a-f]{6}\.jpg$")


def photo_names() -> list[str]:
    try:
        return sorted((p.name for p in PHOTOS.iterdir() if NAME.match(p.name)), reverse=True)
    except FileNotFoundError:
        return []


def save_photo(jpg: bytes) -> str:
    PHOTOS.mkdir(parents=True, exist_ok=True)
    name = dt.datetime.now(KST).strftime("%Y%m%d-%H%M%S-") + secrets.token_hex(3) + ".jpg"
    tmp = PHOTOS / (name + ".part")
    tmp.write_bytes(jpg)
    tmp.replace(PHOTOS / name)
    return name


# ── 사진첩 로그인: 암호에서 만든 값에 서명한 쿠키. 암호를 바꾸면 모두 다시 로그인한다 ──
SIGN = hashlib.sha256(("gallery:" + GALLERY_PASS + ":" + PET_TOKEN).encode()).digest()
COOKIE, STAY = "jaegan", 30 * 86400


def make_cookie(now: float) -> str:
    until = str(int(now + STAY))
    return until + "." + hmac.new(SIGN, until.encode(), hashlib.sha256).hexdigest()


def good_cookie(value: str, now: float) -> bool:
    until, _, sign = value.partition(".")
    return until.isascii() and until.isdigit() and same(sign, hmac.new(SIGN, until.encode(), hashlib.sha256).hexdigest()) and int(until) > now


class Handler(BaseHTTPRequestHandler):
    server_version, sys_version, timeout = "Jaegan", "", 60

    def send(self, code: int, body: bytes = b"", ctype: str = "application/json; charset=utf-8", **headers: str) -> None:
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        base = {"Cache-Control": "no-store", "X-Content-Type-Options": "nosniff", "Referrer-Policy": "same-origin", "X-Robots-Tag": "noindex"}
        for k, v in {**base, **{k.replace("_", "-"): v for k, v in headers.items()}}.items():
            self.send_header(k, v)
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(body)

    def json(self, code: int, obj: object, **headers: str) -> None:
        self.send(code, json.dumps(obj, ensure_ascii=False).encode(), **headers)

    def page(self, name: str, code: int = 200, **fill: str) -> None:
        text = (HERE / name).read_text(encoding="utf-8")
        for k, v in fill.items():
            text = text.replace("{{" + k + "}}", html.escape(v))
        self.send(code, text.encode(), "text/html; charset=utf-8",
                  Content_Security_Policy="default-src 'none'; img-src 'self'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; connect-src 'self'; form-action 'self'; frame-ancestors 'none'; base-uri 'none'")

    def who(self) -> str:     # Traefik 이 맨 뒤에 붙인 주소만 믿는다
        return self.headers.get("X-Forwarded-For", "").split(",")[-1].strip() or self.client_address[0]

    def is_pet(self) -> bool:
        return same(self.headers.get("X-Pet-Token", ""), PET_TOKEN)

    def is_owner(self) -> bool:
        try:
            got = SimpleCookie(self.headers.get("Cookie", "")).get(COOKIE)
        except Exception:
            return False
        return bool(got) and good_cookie(got.value, time.time())

    def same_site(self) -> bool:
        return urlsplit(self.headers.get("Origin", "")).netloc == self.headers.get("Host", "-")

    def body(self, limit: int) -> bytes | None:
        try:
            size = int(self.headers.get("Content-Length", ""))
        except ValueError:
            size = -1
        if not 0 < size <= limit:
            self.close_connection = True
            return None
        data = self.rfile.read(size)
        return data if len(data) == size else None

    def do_GET(self) -> None:  # noqa: N802
        url = urlsplit(self.path)
        if url.path == "/health":
            return self.json(200, {"ok": True, "hermes_set": bool(HERMES_URL and HERMES_KEY), "talk_ai": talk_ai(), "listening_ready": voice._whisper is not None, "translate_set": bool(os.environ.get("GEMINI_KEY")), "notes_ai": notes.ai()})
        if url.path.startswith("/talk/"):
            return self.talk_answer(url.path[6:], parse_qs(url.query))
        if url.path.startswith("/ask/"):
            return self.photo_answer(url.path[5:], parse_qs(url.query))
        if url.path == "/":
            return self.page("gallery.html") if self.is_owner() else self.page("login.html", msg="")
        if not self.is_owner():
            return self.json(401, {"error": "login"})
        if url.path == "/photos":
            names = photo_names()
            return self.json(200, {"count": len(names), "photos": names[:300]})
        name = url.path[len("/photos/"):] if url.path.startswith("/photos/") else ""
        if NAME.match(name) and (PHOTOS / name).is_file():
            return self.send(200, (PHOTOS / name).read_bytes(), "image/jpeg", Cache_Control="private, max-age=86400")
        self.json(404, {"error": "not_found"})

    def talk_answer(self, key: str, q: dict) -> None:
        if not self.is_pet():
            return self.json(401, {"error": "wrong_token"})
        with jobs_lock:
            job = jobs.get(key)
        if not job:
            return self.json(404, {"error": "not_found"})
        wait = q.get("wait", ["0"])[0]
        if not job.done.wait(min(25, int(wait) if wait.isascii() and wait.isdigit() else 0)):
            return self.json(202, {"id": key})
        with jobs_lock:
            jobs.pop(key, None)
        if not job.wav:
            return self.json(500, {"error": "failed"})
        self.send(200, job.wav, "audio/wav", X_Answer=quote(job.answer))

    def photo_answer(self, key: str, q: dict) -> None:
        if not self.is_pet():
            return self.json(401, {"error": "wrong_token"})
        answer = explain.find(key)
        if not answer:
            return self.json(404, {"error": "not_found"})
        page, have, wait = (int(v) if v.isascii() and v.isdigit() else 0 for v in (q.get(k, ["0"])[0][:6] for k in ("page", "have", "wait")))
        sent = q.get("sent", [""])[0][:6]
        if sent.isascii() and sent.isdigit():
            log(f"사진 설명: 재간이가 줄이기·연결·보내기에 쓴 시간 {int(sent) / 1000:.1f}초")
        now = answer.look(page, have, min(20, wait))
        head = {"X_Ver": str(now["size"]), "X_Pages": str(now["pages"]), "X_Done": "1" if now["done"] else "0", "X_Why": now["error"]}
        self.send(200, explain.picture(now["rows"]) if now["rows"] and now["size"] != have else b"", "application/octet-stream", **head)

    def photo(self, data: bytes, q: dict) -> None:
        """사진첩에 담고, ask=1 이면 설명도 시작한다. 하나가 안 돼도 다른 하나는 한다."""
        try:
            jpg = to_jpg(data)
        except ValueError as e:
            return self.json(400, {"error": str(e)})
        ask, keep = q.get("ask") == ["1"], q.get("keep") != ["0"]
        kept = keep and len(photo_names()) < MAX_PHOTOS
        if kept:
            save_photo(jpg)
        elif keep and not ask:
            return self.json(507, {"error": "full"})
        if not ask:
            return self.json(200, {"ok": True})
        if not os.environ.get("GEMINI_KEY"):
            return self.json(200, {"ok": True, "kept": kept, "why": "no_key"})
        self.json(202, {"id": explain.start(jpg, log), "kept": kept})

    def live(self) -> None:
        q = {k: v[0] for k, v in parse_qs(urlsplit(self.path).query).items()}
        data = self.body(MAX_LIVE)
        if not data or len(data) % 2 or not interp.LANG.match(q.get("to", "")):
            return self.json(400, {"error": "bad_sound"})
        if not os.environ.get("GEMINI_KEY"):
            return self.json(503, {"error": "no_key"})
        now = interp.feed(data, q["to"], q.get("new") == "1")
        if now.error:
            log("통역 멈춤: " + now.error)
            return self.json(503, {"error": now.error})
        ver, (src, dst) = now.text()
        head = {"X_Ver": str(ver), "X_Ready": "1" if now.ready else "0"}
        if str(ver) == q.get("have", "0"):
            return self.send(200, **head)
        self.send(200, interp.picture(src, dst), "application/octet-stream", **head)

    def do_POST(self) -> None:  # noqa: N802
        path = urlsplit(self.path).path
        if path == "/live":
            if not self.is_pet() or not live_limit.ok("pet"):
                self.close_connection = True
                return self.json(429 if self.is_pet() else 401, {"error": "too_many" if self.is_pet() else "wrong_token"})
            return self.live()
        if path in ("/talk", "/photo"):
            if not self.is_pet():
                self.close_connection = True
                return self.json(401, {"error": "wrong_token"})
            if not (talk_limit if path == "/talk" else photo_limit).ok("pet"):
                self.close_connection = True
                return self.json(429, {"error": "too_many"})
            at = time.monotonic()
            data = self.body(MAX_AUDIO if path == "/talk" else MAX_PHOTO)
            if not data or len(data) <= 44:
                return self.json(400, {"error": "bad_size"})
            if path == "/talk":
                key = new_job(data)
                return self.json(202, {"id": key}) if key else self.json(429, {"error": "busy"})
            log(f"사진 설명: 재간이에게서 사진 받기 {time.monotonic() - at:.1f}초 ({len(data) // 1000}KB)")      # 느릴 때 와이파이 탓인지 구글 탓인지 가른다
            return self.photo(data, parse_qs(urlsplit(self.path).query))

        if not self.same_site():                       # 다른 사이트가 몰래 누르게 하지 못하게
            self.close_connection = True
            return self.json(403, {"error": "origin"})
        data = self.body(4096) or b""
        if path == "/login":
            if not login_fails.ok(self.who(), add=False):
                return self.page("login.html", 429, msg="여러 번 틀렸어요. 5분 뒤에 다시 해 주세요.")
            if not same(parse_qs(data.decode("utf-8", "replace")).get("pass", [""])[0].strip(), GALLERY_PASS):
                login_fails.ok(self.who())
                return self.page("login.html", 401, msg="암호가 맞지 않아요.")
            return self.send(303, Location="/", Set_Cookie=f"{COOKIE}={make_cookie(time.time())}; Path=/; Max-Age={STAY}; HttpOnly; Secure; SameSite=Strict")
        if not self.is_owner():
            return self.json(401, {"error": "login"})
        if path == "/delete":
            name = data.decode("utf-8", "replace")
            if not NAME.match(name) or not (PHOTOS / name).is_file():
                return self.json(404, {"error": "not_found"})
            (PHOTOS / name).unlink()
            return self.json(200, {"ok": True})
        self.json(404, {"error": "not_found"})

    def log_message(self, fmt, *args) -> None:       # 접속 기록은 남기지 않는다
        pass


def check() -> int:
    """받아쓰기가 되는지 한마디로 시험한다. install.sh 가 부른다."""
    try:
        print("받아쓰기: 돼요 · 들은 말: " + voice.check_hearing())
        return 0
    except Exception as e:
        print(f"받아쓰기: 안 돼요 · {type(e).__name__}: {e}")
        return 1


def main() -> int:
    if "--check" in sys.argv:
        return check()
    if len(PET_TOKEN) < 16 or len(GALLERY_PASS) < 8:
        print("PET_TOKEN(16자 이상)과 GALLERY_PASS(8자 이상)가 필요합니다. install.sh 를 쓰면 저절로 만들어집니다.", file=sys.stderr)
        return 1

    def preload() -> None:
        try:
            voice.whisper()
            log("받아쓰기 준비 끝")
        except Exception as e:
            log(f"받아쓰기 준비 실패(첫 대화 때 다시 해 본다): {type(e).__name__}")

    threading.Thread(target=preload, daemon=True).start()
    notes.start(log)
    log(f"재간이 집 시작: 포트 {PORT}, 대화 {talk_ai()}, 헤르메스 {'설정됨' if HERMES_URL and HERMES_KEY else '아직 없음'}")
    ThreadingHTTPServer(("0.0.0.0", PORT), Handler).serve_forever()
    return 0


if __name__ == "__main__":
    sys.exit(main())
