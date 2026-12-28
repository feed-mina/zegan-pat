"""실시간 통역 자막 · K10 이 듣는 소리를 구글 통역(Gemini Live Translate)에 이어 주고, 자막 그림을 돌려준다

  K10 → POST /live?to=ko  (소리 조각: 16000Hz, 1채널, 16비트)  → 여기 → 구글
  K10 ← 자막 그림 (위 = 들은 말 한 문장, 아래 = 옮긴 말 한 문장)

글자를 여기서 그림으로 그려 보내서, K10 글꼴에 없는 일본어·태국어·아랍어 같은 글자도 화면에 나온다.
구글이 만드는 통역 목소리는 쓰지 않고 버린다. 소리와 글은 저장하지도, 기록에 남기지도 않는다.

시험: python server/interp.py --check   (한국어 한마디를 만들어 영어로 옮겨 본다)
"""

from __future__ import annotations

import base64
import functools
import json
import os
import queue
import re
import sys
import threading
import time
import unicodedata

URL = os.environ.get("GEMINI_LIVE_URL", "wss://generativelanguage.googleapis.com/ws/google.ai.generativelanguage.v1beta.GenerativeService.BidiGenerateContent")
MODELS = os.environ.get("GEMINI_MODEL", "gemini-4-live-translate,gemini-3.5-live-translate-preview").split(",")
LANG = re.compile(r"^[a-z]{2,3}(-[A-Za-z]{2,4})?$")
IDLE = 10             # K10 이 이만큼(초) 조용하면 구글 연결을 닫는다
QUIET = 3.0           # 말이 이만큼 끊기면 앞 문장들은 끝난 것으로 보고, 다음 말부터 새로 짝을 맞춘다
READ = 2.5            # 옮긴 문장은 적어도 이만큼 보여 준 뒤에 다음 문장으로 넘어간다
STEP = 3200           # 구글에 한 번에 보내는 양: 0.1초


# ── 문장 짝짓기 ──
# 들은 말과 옮긴 말은 따로따로, 몇 글자씩, 몇 초 차이로 온다. 문장 끝(. ? ! 。)에서 나눠 순서대로 짝을 맞춘다.
END = re.compile(r"""[.?!…؟][.?!…؟"'”’)\]]*(?=\s)|[。？！।။។][。？！।။។」』”’）]*""")
ENDED = re.compile(r"""[.?!…؟。？！।။។]["'”’)\]」』）]*\s*$""")
NO_DOT = re.compile(r"[\u0e00-\u0eff]\s*$")          # 태국어·라오어는 문장 끝에 점을 안 찍고 한 칸 띄운다
SHORT = re.compile(r"\b(Mr|Mrs|Ms|Dr|St|vs|No)\.\s*$")


def sentences(text: str) -> list[str]:
    out, start = [], 0
    for m in END.finditer(text):
        if not SHORT.search(text[start:m.end()]):
            out.append(text[start:m.end()])
            start = m.end()
    return out + ([text[start:]] if text[start:].strip() else [])


def ended(text: str) -> bool:
    return bool(ENDED.search(text)) and not SHORT.search(text)


def not_korean(text: str) -> bool:
    """한국어로 말했는데 다른 나라 글자로 받아 적혔나. 영어 글자는 "OK" 처럼 섞어 말할 수 있어서 그냥 둔다."""
    letters = [c for c in text if c.isalpha() and not unicodedata.name(c, "").startswith("LATIN")]
    korean = sum(unicodedata.name(c, "").startswith("HANGUL") for c in letters)
    return len(letters) - korean > korean


MISHEARD = "잘 못 들었어요. 한 번 더 말해 주세요."


class Pair:
    def __init__(self) -> None:
        self.src, self.dst, self.src_end, self.dst_end, self.dst_at = "", "", False, False, 0.0


class Captions:
    def __init__(self, korean: bool = False) -> None:
        self.korean = korean                       # 한국어로 말하는 방향인가
        self.pairs, self.shown, self.heard_at = [Pair()], 0, 0.0

    def _quiet(self, now: float) -> None:
        if self.heard_at and now - self.heard_at > QUIET:
            for p in self.pairs:
                p.src_end = p.src_end or bool(p.src)
                p.dst_end = p.dst_end or bool(p.dst or p.src)
        self.heard_at = now

    def heard(self, text: str, now: float) -> None:
        self._quiet(now)
        for s in sentences(text):
            p = self.pairs[-1]
            if p.src_end and not (re.search(r"\d\.$", p.src) and s[:1].isdigit()):    # "3." 다음에 "5" 가 오면 한 숫자다
                p = Pair()
                self.pairs.append(p)
            p.src += s
            p.src_end = ended(p.src)

    def told(self, text: str, now: float) -> None:
        self._quiet(now)
        for s in sentences(text):
            if s[:1].isspace():                       # 옮긴 말에 점이 없으면, 다음 문장을 이미 들었을 때 띄어쓰기에서 넘어간다
                k = next((k for k, p in enumerate(self.pairs) if not p.dst_end), None)
                if k is not None and k < len(self.pairs) - 1 and NO_DOT.search(self.pairs[k].dst):
                    self.pairs[k].dst_end = True
            i = next((i for i, p in enumerate(self.pairs) if not p.dst_end), len(self.pairs) - 1)
            before = next((p for p in reversed(self.pairs[: i + 1]) if p.dst), None)
            if before and re.search(r"\d\.$", before.dst) and s[:1].isdigit():
                p = before
            else:
                if len(self.pairs) - i > 4:       # 너무 밀렸으면 최근 말로 건너뛴다
                    for old in self.pairs[i:-2]:
                        old.dst_end = True
                    i = len(self.pairs) - 2
                p = self.pairs[i]
            if p.dst and ended(p.dst) and s[:1] not in (" ", "") and not s[:1].isdigit():
                s = " " + s
            p.dst += s
            p.dst_end, p.dst_at = ended(p.dst), now
            if p.dst_end and NO_DOT.search(p.src):    # 들은 말에 점이 없으면, 옮긴 말의 문장 끝에 맞춘다
                p.src_end = True

    def view(self, now: float) -> tuple[str, str]:
        """지금 보여 줄 한 쌍. 옮긴 말이 온 가장 최근 쌍을 보여 주다가, 읽을 시간이 지나면 새로 들은 말로 넘어간다."""
        for i in range(self.shown + 1, len(self.pairs)):
            cur, nxt = self.pairs[self.shown], self.pairs[i]
            if nxt.dst or (nxt.src and (not cur.src and not cur.dst or cur.dst_end and now - cur.dst_at >= READ)):
                self.shown = i
        if self.shown > 20:                        # 오래된 문장은 버린다
            self.pairs, self.shown = self.pairs[self.shown:], 0
        p = self.pairs[self.shown]
        if self.korean and not_korean(p.src):      # 태국어·아랍어로 잘못 들은 말은 옮긴 말도 엉뚱하다. 상대에게 보이지 않는다
            return MISHEARD, ""
        return " ".join(p.src.split()), " ".join(p.dst.split())


# ── 자막 그림: 가로 240 × 세로 224, 점 하나에 2비트(진하기 0~3). 위 100줄 = 들은 말, 아래 124줄 = 옮긴 말 ──
W, TOP, BOTTOM, SIDE = 240, 100, 124, 8
FONTS = os.environ.get("FONT_DIR", "/usr/share/fonts")
# 글자마다 맞는 글꼴이 다르다. 여기에 없는 나라 글자는 빈 네모로 보인다
SCRIPTS = (("Thai", "\u0e00-\u0e7f"), ("Lao", "\u0e80-\u0eff"), ("Arabic", "\u0600-\u06ff\u0750-\u077f"), ("Hebrew", "\u0590-\u05ff"),
           ("Devanagari", "\u0900-\u097f"), ("Bengali", "\u0980-\u09ff"), ("Tamil", "\u0b80-\u0bff"), ("Myanmar", "\u1000-\u109f"),
           ("Khmer", "\u1780-\u17ff"), ("CJK", "\u1100-\u11ff\u2e80-\u9fff\uac00-\ud7a3\uf900-\ufaff\uff00-\uffef"))
SCRIPT = [(name, re.compile(f"[{chars}]")) for name, chars in SCRIPTS]
RIGHT_TO_LEFT = ("Arabic", "Hebrew")


@functools.lru_cache(64)
def font(size: int, bold: bool, name: str, face: int = 0):
    from PIL import ImageFont

    path = "opentype/noto/NotoSansCJK-{}.ttc" if name == "CJK" else "truetype/noto/NotoSans" + name + "-{}.ttf"
    return ImageFont.truetype(f"{FONTS}/{path.format('Bold' if bold else 'Regular')}", size, index=face)


def face_of(text: str) -> int:
    """같은 한자도 나라마다 모양이 달라서 글꼴을 고른다: 0 일본 · 1 한국 · 2 중국(간체) · 3 중국(번체)"""
    if re.search(r"[\u3040-\u30ff]", text):
        return 0
    return 1 if re.search(r"[\uac00-\ud7a3]", text) or not re.search(r"[\u4e00-\u9fff]", text) else 2


def script_of(ch: str) -> str:
    return next((name for name, chars in SCRIPT if chars.match(ch)), "")


class Pen:
    """한 글을 그릴 글꼴 묶음. 나라 글자가 섞여 있으면 조각으로 나눠 각자 맞는 글꼴로 그린다."""

    def __init__(self, text: str, size: int, bold: bool) -> None:
        self.size, self.bold, self.face = size, bold, face_of(text)
        found = {script_of(c) for c in text}
        self.base = "CJK" if "CJK" in found else ""        # 영어·숫자·문장 부호는 바탕 글꼴로
        self.rtl = any(s in found for s in RIGHT_TO_LEFT)
        tall = found - {"", "CJK"} or re.search(r"[\u1ea0-\u1ef9]", text)      # 글자 위아래에 표시가 붙는 말은 줄 사이를 넓힌다
        self.step = round(size * (1.5 if tall else 1.28))

    def rise(self, row: str) -> int:
        """기준선 위로 가장 높이 올라가는 점 수"""
        return max([-f.getbbox(t, anchor="ls")[1] for t, f in self.parts(row)] + [0])

    def parts(self, row: str) -> list:
        out: list = []
        for ch in row:
            name = script_of(ch) or (out[-1][0] if ch == " " and out else self.base)
            if out and out[-1][0] == name:
                out[-1][1] += ch
            else:
                out.append([name, ch])
        return [(t, font(self.size, self.bold, n, self.face if n == "CJK" else 0)) for n, t in out]

    def width(self, row: str) -> float:
        return sum(f.getlength(t) for t, f in self.parts(row))

    def draw(self, draw, row: str, y: int) -> None:
        parts, x = self.parts(row), SIDE
        if self.rtl:                                       # 아랍어·히브리어는 오른쪽에서 왼쪽으로
            parts, x = parts[::-1], W - SIDE - round(self.width(row))
        for t, f in parts:
            draw.text((x, y), t, font=f, fill=255, anchor="ls")
            x += f.getlength(t)


def clusters(text: str) -> list[str]:
    """떼면 안 되는 글자끼리 묶는다: 위아래에 붙는 모음·성조, 태국어의 앞 모음과 뒤 글자"""
    out: list[str] = []
    for ch in text:
        glue = out and (unicodedata.category(ch)[0] == "M" or ch in "\u0e33\u0eb3\u200d" or ch in "。、，．！？」』）)…" or out[-1][-1] in "\u094d\u200d"
                        or "\u0e40" <= out[-1][-1] <= "\u0e44" or "\u0ec0" <= out[-1][-1] <= "\u0ec4")
        if glue:
            out[-1] += ch
        else:
            out.append(ch)
    return out


def wrap(text: str, pen: Pen, width: int) -> list[str]:
    rows, cur = [], ""
    for ch in clusters(text):
        if cur and pen.width((cur + ch).rstrip("。、，．！？」』）)…")) > width:   # 문장 부호는 줄 끝에 매단다
            cut = cur.rfind(" ")
            if ch == " ":
                rows.append(cur); cur = ""
                continue
            if cut > 0:
                rows.append(cur[:cut]); cur = cur[cut + 1:]
            else:
                rows.append(cur); cur = ""
        cur += ch
    return rows + ([cur] if cur else [])


def panel(text: str, height: int, sizes: tuple, bold: bool):
    from PIL import Image, ImageDraw

    img = Image.new("L", (W, height))              # 칸마다 따로 그려서 옆 칸으로 넘어가지 않게 한다
    if not text:
        return img
    for size in sizes:
        pen = Pen(text, size, bold)
        rows, room = wrap(text, pen, W - SIDE * 2), height // pen.step
        if len(rows) <= room:
            break
    rows, draw = rows[-room:], ImageDraw.Draw(img)  # 그래도 넘치면 뒷부분만
    top = max(size, pen.rise(rows[0]))
    for i, row in enumerate(rows):
        pen.draw(draw, row, top + i * pen.step)
    return img


def picture(src: str, dst: str) -> bytes:
    from PIL import Image

    img = Image.new("L", (W, TOP + BOTTOM))
    img.paste(panel(src, TOP, (20, 16), False), (0, 0))
    img.paste(panel(dst, BOTTOM, (24, 20, 16), True), (0, TOP))
    return pack(img)


def pack(img) -> bytes:
    """K10 에 보내는 모양: 점 하나에 2비트 (진하기 0~3)"""
    p = img.point([v * 3 // 255 if v % 85 < 43 else v * 3 // 255 + 1 for v in range(256)]).tobytes()
    return bytes(a << 6 | b << 4 | c << 2 | d for a, b, c, d in zip(p[::4], p[1::4], p[2::4], p[3::4]))


# ── 구글과 이어진 한 번의 통역 ──
def why(e: object) -> str:
    """구글이 끊은 까닭을 K10 이 보여 줄 짧은 이름으로"""
    s = str(e).lower()
    if "free tier is not available" in s:
        return "no_free"
    if "api key" in s or "api_key" in s or "401" in s or "403" in s or "permission" in s:
        return "key"
    if "quota" in s or "resource_exhausted" in s or "429" in s or "rate limit" in s:
        return "quota"
    if "location is not supported" in s:
        return "place"
    if "not found" in s or "not supported" in s or "404" in s:
        return "model"
    return "google"


class Live:
    def __init__(self, key: str, to: str):
        self.key, self.to = key, to
        self.sound: queue.Queue = queue.Queue(120)
        self.korean = to.split("-")[0] != "ko"     # 한국어 → 외국어: 말하는 사람은 한국어를 한다
        self.hint = self.korean                    # 그것을 구글에도 알려 준다
        self.lock, self.captions = threading.Lock(), Captions(self.korean)
        self.last, self.ver, self.drawn_at = ("", ""), 0, 0.0
        self.ready, self.closed, self.error, self.detail, self.used = False, False, "", "", time.monotonic()
        threading.Thread(target=self._run, daemon=True).start()

    def push(self, pcm: bytes) -> None:
        self.used = time.monotonic()
        for i in range(0, len(pcm), STEP):
            try:
                self.sound.put_nowait(pcm[i:i + STEP])
            except queue.Full:                     # 구글이 오래 안 붙으면 옛 소리부터 버린다
                try:
                    self.sound.get_nowait()
                except queue.Empty:
                    pass
                self.sound.put_nowait(pcm[i:i + STEP])

    def close(self) -> None:
        self.closed = True

    def idle(self) -> bool:
        return time.monotonic() - self.used > IDLE

    def text(self) -> tuple[int, tuple[str, str]]:
        with self.lock:
            now = time.monotonic()
            got = self.captions.view(now)
            if got != self.last and now - self.drawn_at >= 0.35:   # 글자마다 새 그림을 보내지 않는다
                self.last, self.ver, self.drawn_at = got, self.ver + 1, now
            return self.ver, self.last

    def _run(self) -> None:
        """한 연결은 10분쯤이면 끊긴다. 끊기면 자막은 그대로 두고 다시 잇는다."""
        models, fails = list(MODELS), 0
        while not self.closed and not self.idle():
            started = time.monotonic()
            opened, reason = False, "google"
            try:
                opened = self._talk(models[0].strip())
            except Exception as e:
                reason, self.detail = why(e), f"{type(e).__name__}: {e}"[:200].replace(self.key, "***")
                opened = self.ready and time.monotonic() - started > 20
            self.ready = False
            if self.closed or self.idle():
                break
            if opened:
                fails = 0
                continue
            if self.hint and re.search(r"language_?codes|unknown name|invalid (json|argument|value)|unsupported", self.detail, re.I):
                self.hint = False                  # 말을 알려 주는 칸을 모르는 모델이면 빼고 다시 잇는다
                continue
            if reason == "model" and len(models) > 1:
                models.pop(0)
                continue
            fails += 1
            if reason in ("key", "quota", "place", "model", "no_free") or fails >= 3:
                self.error = reason
                break
            time.sleep(fails)
        self.closed = True

    def _talk(self, model: str) -> bool:
        from websockets.sync.client import connect

        with connect(URL, additional_headers={"x-goog-api-key": self.key}, open_timeout=10, close_timeout=2, max_size=None) as ws:
            ws.send(json.dumps({"setup": {
                "model": "models/" + model,
                "generationConfig": {"responseModalities": ["AUDIO"], "translationConfig": {"targetLanguageCode": self.to, "echoTargetLanguage": False}},
                "inputAudioTranscription": {"languageCodes": ["ko-KR"]} if self.hint else {}, "outputAudioTranscription": {},
            }}))
            if "setupComplete" not in json.loads(ws.recv(timeout=15)):
                raise RuntimeError("no setupComplete")
            self.ready = True
            over = threading.Event()
            threading.Thread(target=self._send, args=(ws, over), daemon=True).start()
            try:
                while not self.closed:
                    try:
                        msg = json.loads(ws.recv(timeout=1))
                    except TimeoutError:
                        if self.idle():
                            return True
                        continue
                    if "goAway" in msg:            # 곧 끊는다는 알림: 먼저 새로 잇는다
                        return True
                    c = msg.get("serverContent") or {}
                    heard, told = ((c.get(k) or {}).get("text") or "" for k in ("inputTranscription", "outputTranscription"))
                    if heard or told:
                        with self.lock:
                            now = time.monotonic()
                            if heard:
                                self.captions.heard(heard, now)
                            if told:
                                self.captions.told(told, now)
                return True
            finally:
                over.set()

    def _send(self, ws, over: threading.Event) -> None:
        try:
            while not over.is_set():
                try:
                    pcm = self.sound.get(timeout=0.5)
                except queue.Empty:
                    continue
                ws.send(json.dumps({"realtimeInput": {"audio": {"mimeType": "audio/pcm;rate=16000", "data": base64.b64encode(pcm).decode()}}}))
        except Exception:
            pass                                   # 받는 쪽이 끊긴 것을 알아채고 다시 잇는다


# ── 재간이는 하나라서 통역도 한 번에 하나만 ──
_now: Live | None = None
_lock = threading.Lock()


def feed(pcm: bytes, to: str, new: bool) -> Live:
    global _now
    with _lock:
        if _now is None or new or _now.to != to or (_now.closed and not _now.error):
            if _now:
                _now.close()
            _now = Live(os.environ.get("GEMINI_KEY", ""), to)
        _now.push(pcm)
        return _now


WHY = {"key": "구글 열쇠가 맞지 않아요. 열쇠를 다시 복사해 주세요.", "quota": "무료로 쓸 수 있는 양을 다 썼어요. 나중에 다시 해 주세요.",
       "no_free": "구글이 이 프로젝트에는 무료를 막아 뒀어요. 「무료 등급」 이라고 보이는 다른 프로젝트의 열쇠를 넣어 주세요.",
       "place": "서버가 있는 나라에서는 구글 통역을 쓸 수 없어요.", "model": "구글 통역 이름이 바뀌었어요.", "google": "구글 통역에 연결하지 못했어요."}


def check() -> int:
    """진짜 구글에 한마디를 보내 본다. 서버에서 translate.sh 가 부른다."""
    import tempfile
    import wave
    from pathlib import Path

    sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "pi5"))
    import talk_server as voice

    with tempfile.TemporaryDirectory() as tmp:
        voice.speak_to_wav("안녕하세요. 만나서 반갑습니다.", tmp + "/a.wav")
        with wave.open(tmp + "/a.wav") as w:
            two = w.readframes(w.getnframes())
    one = b"".join(two[i:i + 2] for i in range(0, len(two), 4)) + b"\0" * 32000 * 6
    live, best = Live(os.environ.get("GEMINI_KEY", ""), "en"), ("", "")
    for i in range(0, len(one), STEP):             # 사람이 말하는 빠르기로 보낸다
        live.push(one[i:i + STEP])
        time.sleep(0.1)
        got = live.text()[1]
        best = got if got[1] else best
        if live.error:
            break
    live.close()
    if live.error or not best[1]:
        print("통역이 안 됐어요: " + WHY.get(live.error, "대답이 오지 않았어요."))
        if live.detail:
            print("구글이 한 말: " + live.detail)
        return 1
    print(f"들은 말: {best[0]}\n옮긴 말: {best[1]}")
    return 0


if __name__ == "__main__":
    sys.exit(check() if "--check" in sys.argv else 1)
