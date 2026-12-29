"""재간이 집 시험. python3 -B server/test_server.py  (필요한 것: numpy, pillow, websockets, 글꼴 fonts-noto-cjk · fonts-noto-core. 받아쓰기·목소리·헤르메스·구글은 가짜로 바꾼다)"""
import base64
import http.client
import json
import os
import struct
import sys
import tempfile
import threading
import time
import unittest
import unittest.mock
import wave
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import unquote, urlencode

TMP = tempfile.TemporaryDirectory()
os.environ.update(PET_TOKEN="t" * 32, GALLERY_PASS="open-sesame", DATA_DIR=TMP.name, HERMES_KEY="hermes-key", HERMES_WAIT="2", TALK_AI="hermes")
sys.path.insert(0, str(Path(__file__).resolve().parent))
import app  # noqa: E402
import connect_hermes as ch  # noqa: E402
import explain  # noqa: E402
import google_talk  # noqa: E402
import interp  # noqa: E402
import notes  # noqa: E402

REAL_TRANSCRIBE = app.voice.transcribe


class Hermes(BaseHTTPRequestHandler):
    seen, mode = [], "ok"

    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        Hermes.seen.append((self.path, dict(self.headers), body))
        if Hermes.mode == "slow":
            time.sleep(3)
        code = {"ok": 200, "slow": 200, "key": 401, "bad": 500}[Hermes.mode]
        out = json.dumps({"choices": [{"message": {"role": "assistant", "content": "**내일** 비가 와요 ☔ [날씨](https://x.y/z)를 봤어요."}}]}).encode()
        self.send_response(code); self.send_header("Content-Length", str(len(out))); self.end_headers()
        try:
            self.wfile.write(out)
        except OSError:
            pass

    def log_message(self, *a):
        pass


class GoogleTalk(BaseHTTPRequestHandler):
    """가짜 구글 대화. modes[모델] = ok · 숫자(오류 번호) · blocked · cut · slow"""
    seen, modes = [], {}

    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        model = self.path.split("/")[-1].split(":")[0]
        GoogleTalk.seen.append((self.path, self.headers.get("x-goog-api-key"), body))
        mode = GoogleTalk.modes.get(model, "ok")
        if mode == "slow":
            time.sleep(2)
        out = {"candidates": [{"content": {"parts": [{"text": "생각", "thought": True}, {"text": "**반가워요!** 민아님 😊"}]}, "finishReason": "STOP"}]}
        if mode == "blocked":
            out = {"promptFeedback": {"blockReason": "SAFETY"}}
        if mode == "cut":
            out = {"candidates": [{"content": {}, "finishReason": "MAX_TOKENS"}]}
        if isinstance(mode, int):
            out = {"error": {"message": "API key not valid" if mode == 400 else "x"}}
        out = json.dumps(out).encode()
        self.send_response(mode if isinstance(mode, int) else 200); self.send_header("Content-Length", str(len(out))); self.end_headers()
        try:
            self.wfile.write(out)
        except OSError:
            pass

    def log_message(self, *a):
        pass


class GitHub(BaseHTTPRequestHandler):
    """가짜 깃허브: files 를 저장소처럼 돌려준다"""
    files, seen, code = {}, [], 200

    @classmethod
    def sha(cls, path):
        return __import__("hashlib").sha1(cls.files[path].encode()).hexdigest()

    def do_GET(self):
        path = self.path.split("/repos/feed-mina/ME/")[1].split("?")[0]
        GitHub.seen.append((path, self.headers["Authorization"]))
        shas = {self.sha(p): p for p in GitHub.files}
        if path == "commits/HEAD":
            out = __import__("hashlib").sha1("".join(sorted(shas)).encode()).hexdigest()
        elif path.startswith("git/trees/"):
            out = json.dumps({"truncated": False, "tree": [{"path": p, "type": "blob", "sha": s, "size": len(GitHub.files[p])} for s, p in shas.items()]})
        else:
            out = GitHub.files[shas[path.split("/")[-1]]]
        out = out.encode()
        self.send_response(GitHub.code); self.send_header("Content-Length", str(len(out))); self.end_headers()
        self.wfile.write(out)

    def log_message(self, *a):
        pass


class Claude(BaseHTTPRequestHandler):
    """가짜 클로드. mode = ok · 오류 번호 · refusal"""
    seen, mode = [], "ok"

    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        Claude.seen.append((self.path, (self.headers["x-api-key"] or self.headers["Authorization"] or "").replace("Bearer ", ""), body))
        out = {"id": "m", "type": "message", "role": "assistant", "model": body["model"], "stop_reason": "refusal" if Claude.mode == "refusal" else "end_turn", "stop_sequence": None,
               "usage": {"input_tokens": 1, "output_tokens": 1}, "content": [{"type": "thinking", "thinking": "SECRET", "signature": "x"}, {"type": "text", "text": "12월 2일 기록에 **별표 단추를 넣기로 했어요."}]}
        code = Claude.mode if isinstance(Claude.mode, int) else 200
        if code != 200:
            out = {"type": "error", "error": {"type": "x", "message": "Your credit balance is too low" if code == 400 else "x"}}
        out = json.dumps(out).encode()
        self.send_response(code); self.send_header("Content-Type", "application/json"); self.send_header("Content-Length", str(len(out))); self.end_headers()
        self.wfile.write(out)

    def log_message(self, *a):
        pass


def serve(handler):
    s = ThreadingHTTPServer(("127.0.0.1", 0), handler)
    threading.Thread(target=s.serve_forever, daemon=True).start()
    return s.server_port


class Google:
    """가짜 구글 통역: 소리 0.2초마다 준비한 말을 한 조각씩 돌려준다."""
    mode, setups, sound, keys, script = "ok", [], bytearray(), [], []

    @classmethod
    def talk(cls, ws):
        cls.keys.append(ws.request.headers.get("x-goog-api-key"))
        cls.setups.append(json.loads(ws.recv())["setup"])
        if cls.mode == "key":
            return ws.close(1007, "API key not valid. Please pass a valid API key.")
        if cls.mode == "quota":
            return ws.close(1011, "You exceeded your current quota, please check your plan")
        if cls.mode == "no_free":
            return ws.close(1008, "The Gemini API free tier is not available for this project. To use the Gemini API, please set up billing")
        if cls.mode == "no_hint" and "languageCodes" in cls.setups[-1]["inputAudioTranscription"]:
            return ws.close(1007, 'Invalid JSON payload received. Unknown name "languageCodes"')
        if cls.mode == "old" and "gemini-4" in cls.setups[-1]["model"]:
            return ws.close(1008, "models/gemini-4-live-translate is not found for API version v1beta")
        ws.send(json.dumps({"setupComplete": {}}).encode())
        n = 0
        for m in ws:
            a = json.loads(m)["realtimeInput"]["audio"]
            assert a["mimeType"] == "audio/pcm;rate=16000"
            cls.sound += base64.b64decode(a["data"])
            n += 1
            if n % 2 == 0 and cls.script:
                k, t = cls.script.pop(0)
                if k == "bye":
                    ws.send(json.dumps({"goAway": {"timeLeft": "1s"}}))
                else:
                    ws.send(json.dumps({"serverContent": {k + "Transcription": {"text": t}, "modelTurn": {"parts": [{"inlineData": {"data": "AAAA"}}]}}}))


class Eye(BaseHTTPRequestHandler):
    """가짜 구글 사진 AI: 준비한 말을 조금씩 흘려보낸다. codes = 모델마다 먼저 돌려줄 오류, slow = 모델마다 말없이 있는 시간(초)"""
    seen, script, codes, slow, gap, cut = [], ["답: 7", "이에요."], {}, {}, 0.05, False

    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        model = self.path.split("/models/")[1].split(":")[0]
        Eye.seen.append((model, self.path, self.headers["x-goog-api-key"], body))
        time.sleep(Eye.slow.get(model, 0))
        code = Eye.codes.get(model, 200)
        if code == 400 and "thinkingConfig" not in body["generationConfig"]:
            code = 200
        self.send_response(code); self.send_header("Connection", "close")
        if Eye.cut:
            self.send_header("Content-Length", "99999")
        self.end_headers()
        if code != 200:
            return self.wfile.write(json.dumps({"error": {"message": {429: "You exceeded your current quota", 400: "Thinking level is bad"}.get(code, "The model is overloaded")}}).encode())
        self.wfile.write(b'data: {"candidates":[{"content":{"parts":[{"text":"SECRET","thought":true}]}}]}\r\n\r\n')
        for t in Eye.script:
            time.sleep(Eye.gap)
            self.wfile.write(b"data: " + json.dumps({"candidates": [{"content": {"parts": [{"text": t}]}}]}).encode() + b"\r\n\r\n"); self.wfile.flush()

    def log_message(self, *a):
        pass


def k10_bmp(w=240, h=320):
    """K10 함수가 만드는 파일과 같은 모양: 66바이트 머리(시작 자리는 54로 잘못 적힘) + 아래 줄부터. 위쪽 절반은 빨강, 아래쪽은 파랑."""
    head = struct.pack("<HIHHIIiiHHIIiiIIIII", 0x4D42, 66 + w * h * 2, 0, 0, 54, 40, w, h, 1, 16, 3, w * h * 2, 0, 0, 0, 0, 0xF800, 0x07E0, 0x001F)
    return head + b"".join(struct.pack("<H", 0xF800 if y < h // 2 else 0x001F) * w for y in range(h - 1, -1, -1))


class Test(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        app.HERMES_URL = f"http://127.0.0.1:{serve(Hermes)}"
        cls.port = serve(app.Handler)
        app.voice.transcribe = lambda p: "내일 날씨 어때"
        app.voice.speak_to_wav = lambda text, out: app.quiet_wav(out, 1)

    def setUp(self):
        Hermes.mode = "ok"
        for p in app.photo_names():
            (app.PHOTOS / p).unlink()
        for limit in (app.talk_limit, app.photo_limit, app.login_fails):
            limit.hits.clear()

    def ask(self, method, path, body=None, **headers):
        c = http.client.HTTPConnection("127.0.0.1", self.port, timeout=30)
        c.request(method, path, body, {k.replace("_", "-"): v for k, v in headers.items()})
        r = c.getresponse()
        return r.status, r.read(), r.headers

    PET = {"X_Pet_Token": "t" * 32}

    def talk(self):
        code, body, _ = self.ask("POST", "/talk", b"x" * 100, **self.PET)
        self.assertEqual(code, 202)
        return self.ask("GET", f"/talk/{json.loads(body)['id']}?wait=20", **self.PET)

    def login(self):
        code, _, h = self.ask("POST", "/login", urlencode({"pass": "open-sesame"}), Origin=f"http://127.0.0.1:{self.port}")
        self.assertEqual(code, 303)
        for word in ("HttpOnly", "Secure", "SameSite=Strict"):
            self.assertIn(word, h["Set-Cookie"])
        return h["Set-Cookie"].split(";")[0]

    def test_talk(self):
        code, wav, h = self.talk()
        self.assertEqual(code, 200)
        self.assertEqual(unquote(h["X-Answer"]), "내일 비가 와요 날씨를 봤어요.")
        with wave.open(__import__("io").BytesIO(wav)) as w:
            self.assertEqual((w.getnchannels(), w.getsampwidth(), w.getframerate()), (2, 2, 16000))
        path, headers, body = Hermes.seen[-1]
        self.assertEqual((path, headers["Authorization"]), ("/v1/chat/completions", "Bearer hermes-key"))
        self.assertTrue(headers["X-Hermes-Session-Id"].startswith("jaegan-2"))
        self.assertEqual(body["messages"][-1], {"role": "user", "content": "내일 날씨 어때"})

    def test_talk_troubles_are_spoken(self):
        for mode, word in (("key", "열쇠"), ("bad", "대답하지 못"), ("slow", "오래 걸려")):
            Hermes.mode = mode
            self.assertIn(word, unquote(self.talk()[2]["X-Answer"]), mode)
        old, app.HERMES_URL = app.HERMES_URL, "http://127.0.0.1:9"
        self.assertIn("꺼져", unquote(self.talk()[2]["X-Answer"]))
        app.HERMES_URL = ""
        self.assertIn("연결되지", unquote(self.talk()[2]["X-Answer"]))
        app.HERMES_URL = old

        Hermes.mode = "ok"

        def boom(*a):
            raise RuntimeError
        speak, app.voice.speak_to_wav = app.voice.speak_to_wav, boom          # 목소리를 못 만들어도 글은 간다
        code, wav, h = self.talk()
        self.assertEqual((code, unquote(h["X-Answer"])[:2]), (200, "내일"))
        app.voice.speak_to_wav = speak

        # 헤르메스 속 AI 로그인이 풀리면 영어 오류가 대답으로 온다
        with unittest.mock.patch.object(app.json, "load", lambda r: {"choices": [{"message": {"content": "HTTP 401: Could not parse your authentication token."}}]}):
            self.assertIn("로그인이 풀렸", app.ask_hermes("안녕"))

    def test_talk_google(self):
        env = {"TALK_AI": "", "GEMINI_KEY": "google-key"}
        with unittest.mock.patch.dict(os.environ, env), unittest.mock.patch.multiple(
                google_talk, URL=f"http://127.0.0.1:{serve(GoogleTalk)}/v1beta", MODELS=["one", "two"], WAIT=1):
            google_talk.forget(); GoogleTalk.seen.clear(); GoogleTalk.modes = {}
            before = len(Hermes.seen)
            self.assertEqual(unquote(self.talk()[2]["X-Answer"]), "반가워요! 민아님")
            path, key, body = GoogleTalk.seen[-1]
            self.assertEqual((path, key), ("/v1beta/models/one:generateContent", "google-key"))
            self.assertNotIn("google-key", path + json.dumps(body))
            self.assertEqual(body["contents"], [{"role": "user", "parts": [{"text": "내일 날씨 어때"}]}])
            self.assertEqual(len(Hermes.seen), before)                           # 헤르메스는 부르지 않는다
            self.assertEqual(json.loads(self.ask("GET", "/health")[1])["talk_ai"], "google")

            self.talk()                                                          # 앞 이야기를 함께 보낸다
            self.assertEqual([c["role"] for c in GoogleTalk.seen[-1][2]["contents"]], ["user", "model", "user"])
            for _ in range(9):
                google_talk.ask("또")
            self.assertEqual(len(GoogleTalk.seen[-1][2]["contents"]), google_talk.KEEP_TURNS * 2 + 1)
            with unittest.mock.patch.object(google_talk, "KEEP_SEC", -1):          # 오래 쉬면 잊는다
                google_talk.ask("새 이야기")
            self.assertEqual(len(GoogleTalk.seen[-1][2]["contents"]), 1)

            for first in (429, 404, 503, "cut"):                                  # 첫 모델이 안 되면 다음 모델
                GoogleTalk.modes = {"one": first}
                self.assertIn("반가워요", app.ask_ai("안녕"), first)
            for modes, word, calls in (({"one": 429, "two": 404}, "다 썼어요", 2), ({"one": 404, "two": 429}, "다 썼어요", 2), ({"one": 404, "two": 404}, "이름이 바뀌", 2),
                                       ({"one": 400}, "열쇠", 1), ({"one": 403}, "열쇠", 1), ({"one": "blocked"}, "대답하기 어려", 1), ({"one": "slow"}, "오래 걸려", 1), ({"one": 500, "two": 500}, "구글이 지금", 2)):
                GoogleTalk.modes, n = modes, len(GoogleTalk.seen)
                self.assertIn(word, app.ask_ai("안녕"), modes)
                self.assertEqual(len(GoogleTalk.seen) - n, calls, modes)
            GoogleTalk.modes = {}
            os.environ["TALK_AI"] = "hermes"                                      # 되돌리기
            self.assertIn("내일 비가", app.ask_ai("안녕"))
            os.environ["TALK_AI"] = "google"; os.environ["GEMINI_KEY"] = ""
            self.assertIn("열쇠", app.ask_ai("안녕"))

    # ── 내 기록으로 답하기 ──
    RULES = {"dirs": ["docs", "memo"], "skip": ["docs/money"], "company_dirs": ["work"], "company_words": ["acme"], "company_ignore": ["acme.example.dev"], "same": {"워크사이클": "work-cycle"}}
    FILES = {
        "docs/2026-12-02/stars/README.md": "---\nx: 1\n---\n# 회의록 즐겨찾기 (2026-12-02)\n\n회의록 목록에 별표 단추를 넣고, 별표한 것만 모아 보는 칸을 만들기로 정했다.\n연락 010-1234-5678, me@home.kr, 비밀번호: hunter2!\n",
        "docs/2026-12-02/stars/README.html": "<title>같은 글</title><p>같은 글 html</p>",
        "docs/2026-12-20/app/guide.html": "<html><head><title>공개용 work-cycle 앱</title><style>별표{}</style></head><body><p>로그인 없이 쓰는 앱을 만든다.</p><script>별표</script><p>주소는 x.acme.example.dev 이고 스토어에 올릴 계획이다.</p></body></html>",
        "docs/2026-12-21/pair/note.md": "# 거래처 이야기\n\nACME 와 나눈 계약 이야기. 단가를 올리기로 했다.\n",
        "docs/money/a.md": "# 가계부\n\n월급과 카드값 이야기를 적은 비밀 글.\n",
        "work/12월/12월03일/회의록.md": "# 회사 회의록\n\n단가 회의에서 납기를 정했다.\n",
        "other/b.md": "# 밖의 글\n\n읽으면 안 되는 폴더의 글이다. 별표 별표.\n",
        "docs/pic.png": "x",
    }

    def notes_on(self, ai, **more):
        GitHub.files, GitHub.code, GitHub.seen = {**self.FILES, "10-Meta/jaegan-notes.json": json.dumps(self.RULES)}, 200, []
        Claude.seen, Claude.mode, GoogleTalk.seen, GoogleTalk.modes = [], "ok", [], {}
        notes.forget(); notes._last.update(at=-1e9, q="", talk=[])
        google = f"http://127.0.0.1:{serve(GoogleTalk)}/v1beta"
        env = {"NOTES_AI": ai, "NOTES_GITHUB_TOKEN": "gh-key", "NOTES_CLAUDE_KEY": "claude-key", "NOTES_GEMINI_KEY": "paid-key", "GEMINI_KEY": "free-key", "ANTHROPIC_BASE_URL": f"http://127.0.0.1:{serve(Claude)}", "TALK_AI": "google", **more}
        for p in (unittest.mock.patch.dict(os.environ, env), unittest.mock.patch.object(notes, "API", f"http://127.0.0.1:{serve(GitHub)}"),
                  unittest.mock.patch.multiple(google_talk, URL=google, MODELS=["one", "two"], WAIT=1)):
            p.start(); self.addCleanup(p.stop)
        google_talk.forget()

    @staticmethod
    def stored():
        con = notes.open_db()
        try:
            return [r[0] for r in con.execute("SELECT path FROM docs ORDER BY path")], "\n".join(r[0] for r in con.execute("SELECT text FROM parts"))
        finally:
            con.close()

    def test_notes_store(self):
        self.notes_on("claude")
        logs = []
        self.assertEqual(notes.sync(logs.append), 2)
        paths, text = self.stored()
        self.assertEqual(paths, ["docs/2026-12-02/stars/README.md", "docs/2026-12-20/app/guide.html"])          # 회사 폴더·회사 낱말·빼라고 한 폴더·밖의 폴더·같은 글 html 은 없다
        asked = [p for p, _ in GitHub.seen]
        for no in ("work/12월/12월03일/회의록.md", "docs/money/a.md", "other/b.md"):
            self.assertNotIn("git/blobs/" + GitHub.sha(no), asked, no)                                            # 받아 오지도 않는다
        for secret in ("1234-5678", "me@home", "hunter2", "ACME"):
            self.assertNotIn(secret, text)
        self.assertEqual({k for _, k in GitHub.seen}, {"Bearer gh-key"})
        self.assertNotIn("별표", "".join(logs)); self.assertNotIn("docs/", "".join(logs))

        GitHub.seen.clear(); notes.sync(logs.append)
        self.assertEqual([p for p, _ in GitHub.seen], ["commits/HEAD"])                                          # 그대로면 더 묻지 않는다
        del GitHub.files["docs/2026-12-02/stars/README.md"], GitHub.files["docs/2026-12-02/stars/README.html"]
        GitHub.files["memo/새 글.md"] = "# 새 글\n\n새로 적은 글을 여기에 담아 둔다."
        GitHub.seen.clear(); notes.sync(logs.append)
        self.assertEqual(self.stored()[0], ["docs/2026-12-20/app/guide.html", "memo/새 글.md"])
        self.assertEqual(len([p for p, _ in GitHub.seen if p.startswith("git/blobs/")]), 2)                       # 설정과 새 글만. 회사 글도 다시 받지 않는다

        GitHub.files["10-Meta/jaegan-notes.json"] = json.dumps({**self.RULES, "dirs": ["memo"]})                 # 읽을 폴더를 줄이면 담은 것도 지운다
        notes.sync(logs.append)
        self.assertEqual(self.stored()[0], ["memo/새 글.md"])
        for bad, why in (("{", "config"), ("{}", "config"), (None, "github_gone")):
            if bad is None:
                del GitHub.files["10-Meta/jaegan-notes.json"]
            else:
                GitHub.files["10-Meta/jaegan-notes.json"] = bad
            with self.assertRaises(notes.Trouble) as e:
                notes.sync(logs.append)
            self.assertEqual(str(e.exception), why)
        for code, why in ((401, "github_key"), (404, "github_gone"), (500, "github")):
            GitHub.code = code
            with self.assertRaises(notes.Trouble) as e:
                notes.sync(logs.append)
            self.assertEqual(str(e.exception), why)

    def test_notes_company(self):
        self.notes_on("claude", NOTES_COMPANY="1")
        self.assertEqual(notes.sync(lambda m: None), 4)
        self.assertIn("납기", notes.find("납기 회의 기록")[0]["text"])
        os.environ["NOTES_AI"] = "google-free"                                                                   # 무료 구글로 바꾸면 켜 두었어도 지운다
        self.assertEqual(notes.sync(lambda m: None), 2)
        self.assertNotIn("납기", self.stored()[1])

    def test_notes_answer(self):
        self.notes_on("claude")
        self.assertIn("아직 기록을 못", app.ask_ai("회의록에 별표 넣기로 했나?"))
        notes.sync(lambda m: None)
        with unittest.mock.patch.object(app.voice, "transcribe", lambda p: "회의록에 별표 넣기로 했나?"):
            self.assertEqual(unquote(self.talk()[2]["X-Answer"]), "12월 2일 기록에 별표 단추를 넣기로 했어요.")
        path, key, body = Claude.seen[-1]
        said = body["messages"][0]["content"]
        self.assertEqual((path, key, len(body["messages"])), ("/v1/messages", "claude-key", 1))
        self.assertIn("별표한 것만", said); self.assertIn("2026-12-02", said); self.assertNotIn("hunter2", json.dumps(body, ensure_ascii=False))
        self.assertEqual(len(GoogleTalk.seen), 0)                                                                # 기록과 질문은 구글로 가지 않는다

        app.ask_ai("그건 누가 정했어?")                                                                            # 이어 묻기: 앞 질문으로 다시 찾는다
        said = Claude.seen[-1][2]["messages"][0]["content"]
        self.assertIn("별표한 것만", said); self.assertIn("재간이: 12월 2일", said)
        app.ask_ai("안녕 반가워")                                                                                  # 보통 말은 하던 대로
        self.assertEqual((len(Claude.seen), len(GoogleTalk.seen)), (2, 1))
        self.assertNotIn("별표", json.dumps(GoogleTalk.seen[-1][2], ensure_ascii=False))
        self.assertIn("못 찾았어요", app.ask_ai("양자컴퓨터 기록 찾아줘")); self.assertEqual(len(Claude.seen), 2)      # 없으면 AI 에 묻지 않는다
        self.assertEqual(notes.find("워크사이클 공개용 앱 어디까지 했어?")[0]["day"], "2026-12-20")
        self.assertNotIn("스타일", notes.find("공개용 앱 기록")[0]["text"])

        for mode, word in ((401, "열쇠"), (429, "양을 다"), (400, "양을 다"), (500, "지금 대답하지"), ("refusal", "대답하기 어려")):
            Claude.mode = mode
            self.assertIn(word, app.ask_ai("별표 회의록 찾아줘"), mode)

    def test_notes_other_ais(self):
        for ai, key in (("google-paid", "paid-key"), ("google-free", "free-key")):
            self.notes_on(ai); notes.sync(lambda m: None)
            self.assertIn("반가워요", app.ask_ai("별표 회의록 찾아줘"))
            self.assertEqual(GoogleTalk.seen[-1][1], key); self.assertEqual(len(Claude.seen), 0)
            GoogleTalk.modes = {"one": 429, "two": 404}
            self.assertIn("다 썼어요", app.ask_ai("별표 회의록 찾아줘"))
        self.notes_on("titles"); notes.sync(lambda m: None)
        self.assertEqual(app.ask_ai("별표 회의록 찾아줘"), "12월 2일 기록 「회의록 즐겨찾기」에 있어요.")
        self.assertEqual((len(Claude.seen), len(GoogleTalk.seen)), (0, 0))
        with unittest.mock.patch("builtins.print") as out:
            self.assertEqual(notes.check(), 0)
        self.assertIn("문서 2개", str(out.mock_calls))

    def test_notes_off(self):
        self.notes_on("")
        self.assertFalse(notes.mine("회의록 찾아줘"))
        self.assertIn("반가워요", app.ask_ai("회의록 찾아줘"))
        notes.DB.write_text("옛 기록"); notes.start(lambda m: None)
        self.assertFalse(notes.DB.exists())                                                                      # 끄면 담아 둔 것을 지운다
        self.assertEqual(len(GitHub.seen), 0)
        os.environ.update(NOTES_AI="claude", NOTES_GITHUB_TOKEN="")
        self.assertEqual(notes.ai(), "")
        self.assertEqual(json.loads(self.ask("GET", "/health")[1])["notes_ai"], "")

    def test_notes_words(self):
        day = __import__("datetime").date(2026, 12, 29)
        for said, span in (("어제 뭐 했어", ("2026-12-28",) * 2), ("지난주 회의", ("2026-12-21", "2026-12-27")), ("이번 달 기록", ("2026-12-01", "2026-12-29")), ("지난달", ("2026-11-01", "2026-11-30")),
                           ("12월 5일 회의", ("2026-12-05",) * 2), ("2월 기록", ("2026-02-01", "2026-02-28")), ("2월 31일", None), ("별표 회의", None)):
            self.assertEqual(notes.when(said, day), span, said)
        self.assertEqual(notes.when("12월 30일", __import__("datetime").date(2027, 1, 2)), ("2026-12-30",) * 2)
        for path, want in (("docs/2026-12-02/x/README.md", "2026-12-02"), ("a/x-20261224.html", "2026-12-24"), ("work/9월/9월03일/x.md", "2026-09-03"), ("a/20269999.md", ""), ("a/b.md", "")):
            self.assertEqual(notes.day_of(path, day), want, path)
        for bad in ("주민 900101-1234567", "카드 1234 5678 9012 3456", "계좌 110-234-567890", "sk-ant-abcdefghijklmnop", "password = 'abc123!'", "토큰: a1b2c3d4e5", "010-1234-5678", "a.b@c.co.kr"):
            self.assertRegex(notes.hide(bad), r"가림|전화번호|메일", bad)
        for good in ("2026-12-29 회의", "버전 1.2.3", "3시 30분에 만나기로 했다", "비밀번호 화면을 고치기로 했다"):
            self.assertEqual(notes.hide(good), good)
        self.assertTrue(all(len(p) <= notes.CHUNK for p in notes.pieces("가나다 " * 900 + "\n" + "줄이다. " * 500)))

    def test_doors(self):
        for m, p in (("POST", "/talk"), ("POST", "/photo"), ("GET", "/talk/abc")):
            self.assertEqual(self.ask(m, p, b"x" * 100 if m == "POST" else None, X_Pet_Token="wrong")[0], 401, p)
            self.assertEqual(self.ask(m, p, b"x" * 100 if m == "POST" else None)[0], 401, p)
        self.assertEqual(self.ask("GET", "/talk/none", **self.PET)[0], 404)
        self.assertEqual(self.ask("GET", "/photos")[0], 401)
        self.assertEqual(self.ask("GET", "/photos", **self.PET)[0], 401)       # 재간이 열쇠로는 사진첩을 못 본다
        self.assertIn("암호".encode(), self.ask("GET", "/")[1])
        self.assertEqual(self.ask("POST", "/login", "pass=open-sesame", Origin="https://evil.example")[0], 403)
        self.assertEqual(self.ask("POST", "/delete", "x", Origin=f"http://127.0.0.1:{self.port}")[0], 401)
        self.assertEqual(self.ask("GET", "/photos", Cookie="jaegan=99999999999.abcd")[0], 401)
        self.assertFalse(app.good_cookie(app.make_cookie(0), 31 * 86400))
        me = {"Origin": f"http://127.0.0.1:{self.port}"}
        self.assertEqual([self.ask("POST", "/login", "pass=no", **me)[0] for _ in range(6)], [401] * 5 + [429])
        self.assertEqual(self.ask("POST", "/login", "pass=open-sesame", **me)[0], 429)
        codes = [self.ask("POST", "/photo", b"x" * 100, **self.PET)[0] for _ in range(41)]
        self.assertEqual((set(codes[:40]), codes[40]), ({400}, 429))

    def test_photo(self):
        from PIL import Image
        code, body, _ = self.ask("POST", "/photo", k10_bmp(), **self.PET)
        self.assertEqual((code, json.loads(body)), (200, {"ok": True}))
        cookie = self.login()
        got = json.loads(self.ask("GET", "/photos", Cookie=cookie)[1])
        self.assertEqual(got["count"], 1)
        name = got["photos"][0]
        self.assertEqual(self.ask("GET", "/photos/" + name)[0], 401)
        code, jpg, h = self.ask("GET", "/photos/" + name, Cookie=cookie)
        img = Image.open(__import__("io").BytesIO(jpg))
        self.assertEqual((code, h["Content-Type"], img.size), (200, "image/jpeg", (240, 320)))
        top, bottom, edge = img.getpixel((120, 40)), img.getpixel((120, 280)), img.getpixel((2, 2))
        self.assertTrue(top[0] > 200 > 60 > top[2] and bottom[2] > 200 > 60 > bottom[0] and edge[0] > 200, (top, bottom, edge))
        for bad in ("../app.py", "%2e%2e/app.py", "x.jpg"):
            self.assertEqual(self.ask("GET", "/photos/" + bad, Cookie=cookie)[0], 404)
        for bad in (b"x" * 200, k10_bmp()[:5000], b"BM" + b"\xff" * 200):
            self.assertEqual(self.ask("POST", "/photo", bad, **self.PET)[0], 400)
        me = {"Cookie": cookie, "Origin": f"http://127.0.0.1:{self.port}"}
        self.assertEqual(self.ask("POST", "/delete", "../x", **me)[0], 404)
        self.assertEqual(self.ask("POST", "/delete", name, **me)[0], 200)
        self.assertEqual(json.loads(self.ask("GET", "/photos", Cookie=cookie)[1])["count"], 0)

    def live(self, to="ko", have=0, new=0, size=6400):
        code, body, h = self.ask("POST", f"/live?to={to}&have={have}&new={new}", b"\1\2" * (size // 2), **self.PET)
        return code, body, h

    def stream(self, times, to="ko", new=1):
        seen, have, code = [], "0", 0
        for i in range(times):
            code, body, h = self.live(to, have, new if i == 0 else 0)
            if code == 200 and body:
                have = h["X-Ver"]
                self.assertEqual(len(body), 240 * 224 // 4)
                seen.append(interp._now.last)
            elif code != 200:
                return code, json.loads(body)["error"], seen
            time.sleep(0.1)
        return code, "", seen

    def test_live(self):
        from websockets.sync.server import serve as ws_serve
        g = ws_serve(Google.talk, "127.0.0.1", 0)
        threading.Thread(target=g.serve_forever, daemon=True).start()
        interp.URL, interp.IDLE = f"ws://127.0.0.1:{g.socket.getsockname()[1]}", 1
        self.assertEqual(self.ask("POST", "/live?to=ko", b"12")[0], 401)
        os.environ.pop("GEMINI_KEY", None)
        self.assertEqual(json.loads(self.live()[1])["error"], "no_key")
        os.environ["GEMINI_KEY"] = "google-key"
        self.assertEqual(self.live(to="../x")[0], 400)
        self.assertEqual(self.live(size=70000)[0], 400)

        Google.script = [("input", "Good"), ("input", " morning."), ("output", "좋은"), ("output", " 아침이에요."), ("bye", ""), ("input", "How are you?"), ("output", "잘 지내세요?")]
        code, err, seen = self.stream(40)
        self.assertEqual((code, err), (200, ""))
        self.assertIn(("Good morning.", "좋은 아침이에요."), seen)
        self.assertEqual(seen[-1], ("How are you?", "잘 지내세요?"))
        s = Google.setups[0]
        self.assertEqual((s["model"], s["generationConfig"]["translationConfig"]["targetLanguageCode"], s["outputAudioTranscription"]), ("models/gemini-4-live-translate", "ko", {}))
        self.assertEqual((len(Google.setups), set(Google.keys)), (2, {"google-key"}))       # 구글이 끊는다고 하면 저절로 다시 잇는다
        self.assertEqual(bytes(Google.sound[:4]), b"\1\2\1\2")
        self.assertEqual(s["inputAudioTranscription"], {})                                    # 외국어를 들을 때는 어느 말인지 구글이 고른다

        Google.script = [("input", "안녕하세요."), ("output", "Hello.")]                       # 버튼: 반대 방향
        self.assertEqual(self.stream(12, "en")[2][-1], ("안녕하세요.", "Hello."))
        self.assertEqual(Google.setups[-1]["generationConfig"]["translationConfig"]["targetLanguageCode"], "en")
        self.assertEqual(Google.setups[-1]["inputAudioTranscription"], {"languageCodes": ["ko-KR"]})   # 한국어로 말한다고 알려 준다
        now = interp._now
        time.sleep(3)
        self.assertTrue(now.closed and not now.error)                                         # K10 이 조용하면 닫는다
        for mode, want in (("key", "key"), ("quota", "quota"), ("no_free", "no_free")):
            Google.mode = mode
            self.assertEqual(self.stream(12)[:2], (503, want))
        Google.mode, Google.script = "old", [("input", "Hi."), ("output", "안녕.")]
        self.assertEqual(self.stream(15)[2][-1], ("Hi.", "안녕."))                             # 새 이름이 없으면 예전 이름으로
        Google.mode, Google.script = "no_hint", [("input", "안녕하세요."), ("output", "Hello.")]
        self.assertEqual(self.stream(15, "en")[2][-1], ("안녕하세요.", "Hello."))                # 그 칸을 모르는 모델이면 빼고 잇는다
        Google.mode = "ok"
        interp._now.close()

    def shoot(self, query="?ask=1"):
        app.photo_limit.hits.clear()
        code, body, _ = self.ask("POST", "/photo" + query, k10_bmp(), **self.PET)
        return code, json.loads(body)

    def read_all(self, key):
        """재간이처럼 받는다: 지금 쪽이 다 차면 다음 쪽으로. (받은 그림 수, 쪽마다 마지막 그림, 까닭)"""
        page, have, got, last = 0, 0, 0, {}
        while True:
            code, pic, h = self.ask("GET", f"/ask/{key}?page={page}&have={have}&wait=5", **self.PET)
            self.assertEqual(code, 200)
            self.assertIn(len(pic), (0, 13440))
            if pic:
                got, have, last[page] = got + 1, int(h["X-Ver"]), pic
            if int(h["X-Pages"]) > page + 1:
                page, have = page + 1, 0
            elif h["X-Done"] == "1":
                return got, last, h["X-Why"]

    def eye(self, **kw):
        explain.URL = f"http://127.0.0.1:{serve(Eye)}/v1beta"
        os.environ["GEMINI_KEY"] = "google-key"
        Eye.seen, Eye.codes, Eye.slow, Eye.gap, Eye.cut = [], {}, {}, 0.05, False
        for k, v in kw.items():
            setattr(Eye, k, v)

    def test_explain(self):
        line = "양쪽에서 똑같이 3을 빼면 값이 그대로예요. "
        self.eye(script=["답: x = 7", "이에요.\n1. "] + [line] * 30)
        before = len(app.photo_names())
        code, got = self.shoot()
        self.assertEqual((code, got["kept"], len(app.photo_names())), (202, True, before + 1))
        many, last, why = self.read_all(got["id"])
        self.assertEqual(why, "")
        self.assertGreater(many, len(last))                                    # 다 끝나기 전에 조금씩 늘어나는 그림이 왔다
        full = explain.pages(explain.clean("".join(Eye.script)))
        self.assertGreater(len(full), 2)
        self.assertEqual(last, {i: explain.picture(p) for i, p in enumerate(full)})     # 끝나고 보면 빠진 줄이 없다
        model, path, key, body = Eye.seen[-1]
        self.assertEqual((model, key), ("gemini-3.5-flash-lite", "google-key"))
        self.assertIn(":streamGenerateContent?alt=sse", path)
        self.assertNotIn("google-key", path)
        from PIL import Image
        import io
        sent = Image.open(io.BytesIO(base64.b64decode(body["contents"][0]["parts"][1]["inlineData"]["data"])))
        self.assertEqual((sent.format, sent.size), ("JPEG", (720, 960)))
        self.assertTrue(sent.getpixel((300, 100))[0] > 200 > 60 > sent.getpixel((300, 100))[2])          # 위쪽 빨강: 뒤집히지 않았다
        self.assertEqual(self.ask("GET", f"/ask/{got['id']}")[0], 401)
        self.assertEqual(self.ask("GET", "/ask/none", **self.PET)[0], 404)
        self.assertEqual(self.ask("GET", f"/ask/{got['id']}?page=x&have=-1&wait=z", **self.PET)[0], 200)
        self.assertNotIn("SECRET", "".join(explain.find(got["id"]).raw))
        code, got = self.shoot("?ask=1&keep=0")                                # 사진첩에는 안 담는다
        self.assertEqual((code, got["kept"], len(app.photo_names())), (202, False, before + 1))
        self.read_all(got["id"])
        self.assertEqual(self.shoot("")[1], {"ok": True})                      # 예전 재간이 프로그램은 그대로 된다

    def test_explain_troubles(self):
        self.eye(script=["답: 7"], codes={"gemini-3.5-flash-lite": 429, "gemini-3.6-flash": 503})        # 무료 양을 다 쓰면 다음 모델로
        self.assertEqual(self.read_all(self.shoot()[1]["id"])[2], "")
        self.assertEqual([m for m, *_ in Eye.seen], ["gemini-3.5-flash-lite", "gemini-3.6-flash", "gemini-3.1-flash-lite"])
        self.eye(codes={"gemini-3.5-flash-lite": 400})                                                   # 생각 설정을 모르면 빼고 한 번 더
        self.assertEqual(self.read_all(self.shoot()[1]["id"])[2], "")
        self.assertEqual([("thinkingConfig" in b["generationConfig"]) for *_, b in Eye.seen], [True, False])
        for code, word in ((429, "quota"), (503, "busy"), (403, "key")):
            self.eye(codes={m: code for m in explain.MODELS})
            self.assertEqual(self.read_all(self.shoot()[1]["id"])[1:], ({}, word))
        self.eye(script=[" "])
        self.assertEqual(self.read_all(self.shoot()[1]["id"])[2], "blank")
        self.eye(script=["답: 7"], cut=True)                                                        # 말하다 끊기면 온 데까지
        _, last, why = self.read_all(self.shoot()[1]["id"])
        self.assertEqual((len(last), why in ("", "cut")), (1, True))
        os.environ["GEMINI_KEY"] = ""
        self.assertEqual(self.shoot()[1]["why"], "no_key")
        self.eye(script=["하나 "] * 40, gap=0.1)                                                     # 새로 찍으면 앞 설명은 멈춘다
        first = explain.find(self.shoot()[1]["id"])
        time.sleep(0.4); self.shoot(); time.sleep(0.4)
        size = len(first.raw); time.sleep(0.4)
        self.assertEqual(len(first.raw), size)

    def test_photo_jpg(self):
        """새 재간이 프로그램은 JPG 로 줄여 보낸다."""
        import io
        from PIL import Image
        out = io.BytesIO()
        img = Image.new("RGB", (240, 320), (0, 0, 255)); img.paste((255, 0, 0), (0, 0, 240, 160)); img.save(out, "JPEG", quality=85)
        jpg = out.getvalue()
        self.eye(script=["답: 7"])
        code, body, _ = self.ask("POST", "/photo?ask=1", jpg, **self.PET)
        got = json.loads(body)
        self.assertEqual((code, got["kept"]), (202, True))
        self.assertEqual(self.ask("GET", f"/ask/{got['id']}?sent=812", **self.PET)[0], 200)
        self.assertEqual(self.ask("GET", f"/ask/{got['id']}?sent=x", **self.PET)[0], 200)
        self.assertEqual(self.read_all(got["id"])[2], "")
        sent = Image.open(io.BytesIO(base64.b64decode(Eye.seen[-1][3]["contents"][0]["parts"][1]["inlineData"]["data"])))
        self.assertEqual(sent.size, (720, 960))
        self.assertTrue(sent.getpixel((300, 100))[0] > 200 > 60 > sent.getpixel((300, 100))[2])
        self.assertEqual((app.PHOTOS / app.photo_names()[0]).read_bytes(), jpg)                    # 다시 줄이지 않고 그대로 둔다
        big = io.BytesIO(); Image.new("RGB", (2000, 20)).save(big, "JPEG")
        for bad in (jpg[:len(jpg) // 2], b"\xff\xd8" + b"x" * 200, big.getvalue()):
            code, body, _ = self.ask("POST", "/photo?ask=1", bad, **self.PET)
            self.assertEqual((code, json.loads(body)["error"]), (400, "bad_jpg"))

    def test_explain_hurry(self):
        """실물에서 본 일(2026-12-29): 첫 모델이 40초 동안 말이 없었다. 이제는 기다리지 않고 다음 모델에도 묻는다."""
        old, explain.HURRY = explain.HURRY, 0.4
        self.addCleanup(setattr, explain, "HURRY", old)
        one, two, three, four = explain.MODELS
        self.eye(script=["답: 7", "이에요."], slow={one: 4})
        at, key = time.monotonic(), self.shoot()[1]["id"]
        _, last, why = self.read_all(key)
        self.assertLess(time.monotonic() - at, 2)
        self.assertEqual((explain.find(key).model, explain.find(key).raw, why, len(last)), (two, "답: 7이에요.", "", 1))
        self.assertEqual([m for m, *_ in Eye.seen], [one, two])
        self.eye(script=["답: ", "7"], slow={one: 0.7, two: 0.6})                                     # 늦게 시작한 첫 모델이 먼저 말하면 그 말만 쓴다
        key = self.shoot()[1]["id"]; self.read_all(key); time.sleep(0.6)
        self.assertEqual((explain.find(key).model, explain.find(key).raw), (one, "답: 7"))
        self.eye(slow={one: 1}, codes={one: 503, two: 503})                                          # 늦은 첫 모델이 결국 안 돼도 다른 모델의 답이 나온다
        key = self.shoot()[1]["id"]; self.assertEqual(self.read_all(key)[2], "")
        self.assertEqual(explain.find(key).model, three)
        self.eye(slow={m: 0.6 for m in explain.MODELS}, codes={m: 429 for m in explain.MODELS})      # 모두 안 되면 까닭 하나로 끝난다
        self.assertEqual(self.read_all(self.shoot()[1]["id"])[1:], ({}, "quota"))
        self.eye(slow={one: 1})                                                                      # 새로 찍으면 앞 사진은 더 묻지 않는다
        first = explain.find(self.shoot()[1]["id"]); second = self.shoot()[1]["id"]
        self.read_all(second); time.sleep(0.8)
        self.assertEqual((first.raw, first.done), ("", True))
        self.assertLessEqual(len([1 for m, *_ in Eye.seen if m == two]), 1)

    def test_explain_check(self):
        import contextlib
        import io
        self.eye(script=["답: 3/10", "이에요."], codes={explain.MODELS[1]: 503})
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            self.assertEqual(explain.check(), 0)
        self.assertIn("gemini-3.5-flash-lite: 첫 글", out.getvalue())
        self.assertIn("답: 3/10이에요.", out.getvalue())
        self.assertIn("gemini-3.6-flash: 안 됨 (busy", out.getvalue())
        self.assertNotIn("google-key", out.getvalue())

    def test_explain_text(self):
        self.assertEqual(explain.clean("## 풀이\n**답** $\\frac{1}{2} \\times \\sqrt{4}$ 😀\n* 끝"), "풀이\n답 1/2 × √(4) \n- 끝")
        text = "답: 3/4 × √2 ≤ x² 日本語 しずか\n\n" + "가나다라 마바사 " * 60
        for cut in range(10, len(text), 37):                                   # 글이 늘어나도 이미 다 찬 쪽은 바뀌지 않는다
            now, then = explain.pages(text[:cut]), explain.pages(text)
            self.assertEqual(now[:-1], then[:len(now) - 1])
        self.assertLessEqual(len(explain.pages("가" * 9000)), explain.MAX_PAGES)

    def test_korean_side(self):
        c = interp.Captions(korean=True)                                       # 사진에 찍힌 그대로: 한국어를 태국어로 들음
        c.heard("ครับ ผม", 0); c.told("Yes, sir.", 0.5)
        self.assertEqual(c.view(1), (interp.MISHEARD, ""))
        c.heard("역이 어디예요?", 5); c.told("Where is the station?", 5.5)      # 다시 말하면 보통대로
        self.assertEqual(c.view(6), ("역이 어디예요?", "Where is the station?"))
        for bad in ("مرحبا", "しずか", "Привет", "你好"):
            self.assertTrue(interp.not_korean(bad), bad)
        for good in ("네", "OK", "카페 latte 주세요", "3시 30분", "", "ㅋㅋ", "Seoul역"):
            self.assertFalse(interp.not_korean(good), good)
        c = interp.Captions()
        c.heard("ครับ ผม", 0); c.told("네.", 0.5)                               # 외국어 → 한국어는 어느 말이든 그대로
        self.assertEqual(c.view(1), ("ครับ ผม", "네."))

    def test_captions(self):
        c = interp.Captions()
        c.heard("It costs 3.", 0); c.heard("5 dollars.", 0.1); c.told("3.", 1); c.told("5달러예요.", 1.1)
        self.assertEqual(c.view(1.2), ("It costs 3.5 dollars.", "3.5달러예요."))
        c.heard(" Mr. Kim is here. Next one", 1.3)                                            # 읽을 시간을 준 뒤 다음 문장으로
        self.assertEqual(c.view(2)[1], "3.5달러예요.")
        self.assertEqual(c.view(4), ("Mr. Kim is here.", ""))
        c.told("김 씨가 왔어요.", 4); c.told(" 다음", 4.2)
        self.assertEqual(c.view(4.3), ("Next one", "다음"))
        c = interp.Captions()                                                                  # 한 문장이 두 문장으로 옮겨져도 한 쌍에 둔다
        c.heard("こんにちは、元気ですか。", 0); c.told("안녕하세요.", 1); c.told("잘 지내세요?", 1.2)
        self.assertEqual(c.view(1.3), ("こんにちは、元気ですか。", "안녕하세요. 잘 지내세요?"))
        c.heard("はい。いいえ。", 9)                                                             # 쉬었다가 말하면 새로 짝을 맞춘다
        c.told("네.", 10)
        self.assertEqual(c.view(10), ("はい。", "네."))
        c = interp.Captions()
        for i in range(12):
            c.heard(f" Number {i}.", i)
        c.told("열째.", 12)                                                                    # 많이 밀리면 최근 말로 건너뛴다
        self.assertEqual(c.view(12)[0], "Number 10.")

        c = interp.Captions()                                                                  # 태국어는 점이 없다: 옮긴 말의 문장 끝에 맞춘다
        c.heard("สวัสดีครับ", 0); c.told("안녕하세요.", 1); c.heard(" ไปสถานี", 1.2)
        c.told(" 역에 가요.", 2)
        self.assertEqual(c.view(2), ("ไปสถานี", "역에 가요."))
        c = interp.Captions()
        c.heard("안녕하세요. 역에 가요.", 0); c.told("สวัสดี", 1); c.told(" ไปสถานี", 1.5)
        self.assertEqual(c.view(2), ("역에 가요.", "ไปสถานี"))

    def test_letters(self):
        self.assertEqual(interp.clusters("ไหนกำ"), ["ไห", "น", "กำ"])                          # 떼면 안 되는 글자
        for text in ("สวัสดีครับ", "Xin lỗi ạ", "¿Dónde está?", "Où êtes-vous", "مرحبا 10", "नमस्ते", "Привет", "Өглөө", "សួស្តី", "請問"):
            pen = interp.Pen(text, 24, True)
            for part, f in pen.parts(text):                                                    # 글꼴에 없는 글자(빈 네모)가 없어야 한다
                box = f.getmask("\uffff").getbbox()
                for ch in part:
                    if not ch.isspace() and not __import__("unicodedata").combining(ch):
                        self.assertFalse(f.getmask(ch).getbbox() == box and bytes(f.getmask(ch)) == bytes(f.getmask("\uffff")), (text, ch))
            self.assertLessEqual(max(pen.width(r) for r in interp.wrap(text * 6, pen, 224)), 224 + 24)

    def test_marks(self):
        for text in ("ที่นี่ ผู้ใหญ่", "Ấy Ổn Ễ", "أإآ", "हिन्दी"):                                   # 글자 위에 붙는 표시가 잘리지 않는다
            pen = interp.Pen(text, 24, True)
            img = interp.panel(text, 124, (24,), True)
            self.assertGreaterEqual(img.getbbox()[1], 0)
            self.assertGreaterEqual(img.getbbox()[3] - img.getbbox()[1], pen.rise(interp.wrap(text, pen, 224)[0]) - 1)

    def test_picture(self):
        self.assertEqual(set(interp.picture("", "")), {0})
        long = "This is a very long sentence that keeps going " * 8
        for src, dst in (("明日は雨です。", "내일은 비가 와요."), (long, "아주 긴 문장입니다 " * 30), ("你好", "x" * 300)):
            self.assertEqual(len(interp.picture(src, dst)), 13440)

    def test_hearing(self):
        """진짜 load_wav 로 K10 모양의 녹음을 연다. 받아쓰기 모델만 가짜다."""
        import types
        import numpy as np

        def wav(left, right, rate=16000):
            p = os.path.join(TMP.name, "hear.wav")
            with wave.open(p, "wb") as w:
                w.setnchannels(2); w.setsampwidth(2); w.setframerate(rate)
                w.writeframes(np.stack([left, right], 1).astype("<i2").tobytes())
            return p

        t = np.arange(16000 * 5) / 16000
        tone, none = np.sin(2 * np.pi * 220 * t), np.zeros(len(t))
        for size in (8000, 400, 60):                                              # 작게 녹음돼도 같은 크기로 키운다
            got = app.voice.load_wav(wav(none + 900, tone * size + 900))          # 한쪽 마이크만 들리고, 둘 다 치우쳐 있다
            self.assertEqual((got.dtype, len(got)), (np.float32, 80000))
            self.assertAlmostEqual(float(np.abs(got).max()), 0.5, delta=0.03)
        self.assertEqual(len(app.voice.load_wav(wav(tone[:40000] * 900, none[:40000], 8000))), 80000)
        for quiet in (wav(none + 900, none), wav(tone[:100] * 9000, none[:100])):
            with self.assertRaises(app.voice.TooQuiet):
                app.voice.load_wav(quiet)

        calls = []

        def model(answers):
            def transcribe(sound, language, beam_size, vad_filter):
                assert isinstance(sound, np.ndarray)                              # 파일 이름을 넘기면 av 부품이 열다가 고장 난다
                calls.append(vad_filter)
                return [types.SimpleNamespace(text=x, no_speech_prob=n, avg_logprob=-0.3) for x, n in answers.get(vad_filter, [])], None
            return lambda: types.SimpleNamespace(transcribe=transcribe)

        loud, old, fake = wav(tone * 3000, none), app.voice.whisper, app.voice.transcribe
        app.voice.transcribe = REAL_TRANSCRIBE
        try:
            app.voice.whisper = model({True: [(" 안녕", 0.1)]})
            self.assertEqual((app.voice.listen(loud)[0], calls), ("안녕", [True]))
            app.voice.whisper = model({False: [(" 재간아", 0.2), (" 시청해 주셔서 감사합니다", 0.9)]})
            self.assertEqual(app.voice.listen(loud)[0], "재간아")                 # 지어낸 말은 버린다
            app.voice.whisper = model({})
            self.assertIn("못 알아들었어요", app.voice.listen(loud)[1])
            self.assertIn("거의 안 들렸어요", app.voice.listen(wav(none, none))[1])
            app.voice.whisper = lambda: 1 / 0
            self.assertIn("고장", app.voice.listen(wav(tone * 3000, none))[1])
        finally:
            app.voice.whisper, app.voice.transcribe = old, fake

    def test_tidy(self):
        long = "이것은 아주 긴 대답이에요. " * 30
        self.assertLessEqual(len(app.tidy(long)), 200)
        self.assertTrue(app.tidy(long).endswith("."))
        self.assertEqual(app.tidy("- 하나\n- 둘"), "하나 둘")
        self.assertEqual(app.tidy(None), "음, 다시 한 번 말해 주세요.")

    def test_hermes_settings(self):
        plain = "model: x\nplatform_toolsets:\n  cli: [hermes-cli]\n  telegram: [hermes-telegram]\nother: 1\n"
        on = ch.config_text(plain)
        self.assertIn("platform_toolsets:\n  api_server: [web, memory, todo]\n  cli:", on)
        self.assertEqual(ch.config_text(on), on)
        self.assertEqual(ch.config_off(on, plain), plain)
        none = "model: x\n"
        self.assertEqual(ch.config_off(ch.config_text(none), none).strip(), none.strip())
        self.assertIsNone(ch.config_text("platform_toolsets: {cli: [a]}\n"))
        own = "platform_toolsets:\n  api_server: [web]\n"
        self.assertEqual((ch.config_text(own), ch.config_off(own, own)), (own, own))
        env = "TELEGRAM_BOT_TOKEN=abc\nAPI_SERVER_ENABLED=false\n"
        new = ch.env_text(env, "k" * 64)
        self.assertEqual(new, "TELEGRAM_BOT_TOKEN=abc\nAPI_SERVER_ENABLED=true\nAPI_SERVER_HOST=0.0.0.0\nAPI_SERVER_KEY=" + "k" * 64 + "\n")
        self.assertEqual(ch.old_key(new), "k" * 64)
        self.assertEqual(ch.old_key("API_SERVER_KEY=short\n"), "")
        self.assertEqual(ch.env_off(new + "LATER=1\n", env), "TELEGRAM_BOT_TOKEN=abc\nLATER=1\nAPI_SERVER_ENABLED=false\n")


if __name__ == "__main__":
    unittest.main()
