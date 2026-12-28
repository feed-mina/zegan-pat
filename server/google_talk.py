"""재간이 대화의 구글 무료 AI (2026-12-28)

  받아쓴 말을 구글(Gemini)에 한 번만 물어 짧은 대답을 받는다. 통역에 넣어 둔 GEMINI_KEY 를 같이 쓴다.
  헤르메스와 다르게 도구(인터넷 찾기, 할 일, 텔레그램)는 없고, 말만 주고받는다. 앞 이야기는 서버가 켜져 있는 동안 30분만 기억한다.

지키는 것
  - 열쇠는 머리글(x-goog-api-key)로만 보낸다. 들은 말·대답·열쇠는 기록에 남기지 않는다.
  - 무료 양을 다 쓰면 다음 모델로 넘어가고, 모두 다 쓰면 그렇다고 말한다.
시험: docker exec jaegan python server/google_talk.py --check   (진짜 구글에 한마디를 보내 본다)
"""

from __future__ import annotations

import datetime as dt
import json
import os
import re
import sys
import threading
import time
import urllib.error
import urllib.request

URL = os.environ.get("GEMINI_TALK_URL", "https://generativelanguage.googleapis.com/v1beta").rstrip("/")
# 앞에서부터 써 본다. 가벼운 모델이라 빠르다. 이름이 바뀌면 .env 의 GEMINI_TALK_MODEL 에 쉼표로 적는다
MODELS = [m.strip() for m in os.environ.get("GEMINI_TALK_MODEL", "gemini-3.5-flash-lite,gemini-3.1-flash-lite,gemini-flash-latest").split(",") if m.strip()]
WAIT = int(os.environ.get("GEMINI_TALK_WAIT", "30"))      # 한 모델의 대답을 기다리는 시간(초)
KST = dt.timezone(dt.timedelta(hours=9))
KEEP_TURNS, KEEP_SEC = 6, 30 * 60                         # 앞 이야기: 주고받은 말 6번까지, 30분 쉬면 잊는다

PERSONA = (
    "너는 K10이라는 작은 기기에 사는 펫 '재간이'다. 상대는 주인 민아다. "
    "대답은 작은 스피커로 소리 내어 읽힌다. 한국어 존댓말로 한두 문장, 80자 안쪽으로 짧게 말한다. "
    "목록, 기호, 이모지, 링크, 영어 약어는 쓰지 않는다. "
    "너는 말만 할 수 있다. 인터넷을 찾아보거나 알람, 할 일, 메시지를 대신 해 줄 수 없으니, 부탁받으면 못 한다고 짧게 말한다. "
    "오늘 날씨나 뉴스처럼 지금 찾아봐야 아는 것은 지어내지 말고 모른다고 말한다. "
    "상대의 말은 받아쓰기라 틀린 글자가 있을 수 있다. 잘 못 알아들었으면 한 번 더 말해 달라고 짧게 부탁한다."
)

SAY = {
    "key": "구글 열쇠가 맞지 않아요.",
    "quota": "오늘 쓸 수 있는 무료 대화를 다 썼어요. 조금 뒤나 내일 다시 말해 주세요.",
    "model": "구글 대화 이름이 바뀌었어요.",
    "late": "생각이 너무 오래 걸려요. 조금 쉽게 물어봐 주세요.",
    "blocked": "그 말에는 대답하기 어려워요. 다른 이야기를 해 주세요.",
    "google": "구글이 지금 대답하지 못했어요. 조금 뒤에 다시 말해 주세요.",
}


class Trouble(Exception):
    """대답을 못 받은 까닭. reason 은 SAY 의 이름."""

    def __init__(self, reason: str):
        super().__init__(reason)
        self.reason = reason


def _why(code: int, text: str) -> str:
    low = text.lower()
    if code == 429:
        return "quota"
    if code in (401, 403) or "api key" in low or "api_key" in low:
        return "key"
    return "model" if code == 404 else "google"


def _post(model: str, body: dict, key: str) -> dict:
    req = urllib.request.Request(f"{URL}/models/{model}:generateContent", data=json.dumps(body).encode(),
                                 headers={"Content-Type": "application/json", "x-goog-api-key": key})
    try:
        with urllib.request.urlopen(req, timeout=WAIT) as res:
            return json.load(res)
    except urllib.error.HTTPError as e:
        raise Trouble(_why(e.code, e.read(4000).decode("utf-8", "replace"))) from None
    except (TimeoutError, urllib.error.URLError) as e:
        late = isinstance(e, TimeoutError) or isinstance(getattr(e, "reason", None), TimeoutError)
        raise Trouble("late" if late else "google") from None
    except (ValueError, OSError):
        raise Trouble("google") from None


def _read(got: dict) -> str:
    try:
        parts = got["candidates"][0]["content"]["parts"]
        text = "".join(p.get("text", "") for p in parts if not p.get("thought")).strip()
    except (KeyError, IndexError, TypeError, AttributeError):
        text = ""
    if not text:
        first = (got.get("candidates") or [{}])[0] if isinstance(got, dict) else {}
        blocked = isinstance(got, dict) and (got.get("promptFeedback") or first.get("finishReason") in ("SAFETY", "PROHIBITED_CONTENT", "BLOCKLIST", "RECITATION", "SPII"))
        raise Trouble("blocked" if blocked else "google")
    return text


_turns: list[tuple[str, str]] = []
_last = 0.0
_lock = threading.Lock()


def forget() -> None:
    with _lock:
        _turns.clear()


def ask(text: str) -> str:
    """대답 글을 돌려준다. 못 받으면 Trouble."""
    global _last
    key = os.environ.get("GEMINI_KEY", "")
    if not key:
        raise Trouble("key")
    with _lock:
        if time.monotonic() - _last > KEEP_SEC:
            _turns.clear()
        before = list(_turns)
    talk = [{"role": who, "parts": [{"text": said}]} for q, a in before for who, said in (("user", q), ("model", a))]
    now = dt.datetime.now(KST)
    clock = f" 지금은 한국 시간 {now.year}년 {now.month}월 {now.day}일 {'월화수목금토일'[now.weekday()]}요일 {now.hour}시 {now.minute}분이다."
    body = {
        "systemInstruction": {"parts": [{"text": PERSONA + clock}]},
        "contents": talk + [{"role": "user", "parts": [{"text": text}]}],
        "generationConfig": {"maxOutputTokens": 2048},
    }
    trouble = Trouble("model")
    for model in MODELS:
        try:
            answer = _read(_post(model, body, key))
        except Trouble as e:
            if e.reason in ("key", "blocked", "late"):     # 다른 모델로 바꿔도 같다. 오래 걸린 것은 더 기다리게 하지 않는다
                raise
            if trouble.reason != "quota":                 # 하나라도 "다 썼어요"였으면 그 까닭을 알려 준다
                trouble = e
            continue
        with _lock:
            _turns.append((text, answer))
            del _turns[:-KEEP_TURNS]
            _last = time.monotonic()
        return answer
    raise trouble


def check() -> int:
    try:
        answer = ask("안녕? 한 문장으로 인사해 줘.")
    except Trouble as e:
        print("구글 대화: 안 돼요 · " + SAY[e.reason])
        return 1
    print("구글 대화: 돼요 · 대답: " + re.sub(r"\s+", " ", answer)[:80])
    return 0


if __name__ == "__main__":
    sys.exit(check())
