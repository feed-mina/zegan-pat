"""재간이 집 시험. python3 -B server/test_server.py  (필요한 것: pillow. 받아쓰기·목소리·헤르메스는 가짜로 바꾼다)"""
import http.client
import json
import os
import struct
import sys
import tempfile
import threading
import time
import unittest
import wave
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import unquote, urlencode

TMP = tempfile.TemporaryDirectory()
os.environ.update(PET_TOKEN="t" * 32, GALLERY_PASS="open-sesame", DATA_DIR=TMP.name, HERMES_KEY="hermes-key", HERMES_WAIT="2")
sys.path.insert(0, str(Path(__file__).resolve().parent))
import app  # noqa: E402
import connect_hermes as ch  # noqa: E402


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


def serve(handler):
    s = ThreadingHTTPServer(("127.0.0.1", 0), handler)
    threading.Thread(target=s.serve_forever, daemon=True).start()
    return s.server_port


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
