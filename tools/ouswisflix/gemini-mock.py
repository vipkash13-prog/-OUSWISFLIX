#!/usr/bin/env python3
"""OUSWISFLIX: the emulator test's stand-in for Gemini, so no test ever spends the owner's key or its daily allowance.
The emulator's build asks here (tools/build.sh SB_GEMINI_TESTBUILD) with a stand-in key; this answers each kind of
question the app asks with made-up Arabic replies in the shape Gemini gives: a catalogue text's translation
(core/mtrans.c), subtitle lines one for one (core/subtrfmt.c), Live TV's guide texts (core/xtguide.c), and Story World's names and bonds (core/storyfmt.c).
Each request is logged (its kind only); one with any other key is logged as an error.
OUSWISFLIX: the AI after Gemini (core/aichain.c) asks here too, each with its own stand-in key and in its own shape
(OpenAI's chat): Groq (/groq/...), OpenRouter (/openrouter/...) and DeepSeek (/deepseek/..., with the key the test
types on the phone's page: DeepSeek is never built in). The test makes any of them fail (/mock/fail?who=gemini,groq
&code=429; who= empty: none fails) to see the next one take the same question.
OUSWISFLIX: the app's own server (tools/ouswisflix/proxy) keeps those keys now, never the app: in the emulator's test the
server's own code runs on this machine (proxy/local.mjs) with the same stand-in keys, and asks here as it asks the real
services; so does it for SubDL (/subdl/...) and Subsource (/subsource/...), answered here with a made-up Arabic
subtitle (a .zip from /subfile/...). SubDL's list gives its files' addresses with the key in them, as the real one
does: the server has to take it out, and a file asked here with the key still in it is logged as an error.
Usage: gemini-mock.py <port>"""
import io, json, sys, zipfile
from urllib.parse import urlparse, parse_qs
from http.server import ThreadingHTTPServer, BaseHTTPRequestHandler

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 8091
KEY = "ouswisflix-emulator-stand-in-key-not-real"
REFUSED = "ouswisflix-emulator-old-key-refused-not-real"   # (OUSWISFLIX: a user's own key Google no longer takes)
ALT = {"groq": "ouswisflix-emulator-groq-stand-in-not-real", "openrouter": "ouswisflix-emulator-openrouter-stand-in-not-real",
       "deepseek": "ouswisflix-emulator-deepseek-typed-on-the-phone"}
ALT_PATH = {"groq": ("/groq/openai/v1/chat/completions", "/groq/openai/v1/models"), "openrouter": ("/openrouter/api/v1/chat/completions", "/openrouter/api/v1/key"),
            "deepseek": ("/deepseek/chat/completions", "/deepseek/models")}
SUBKEY = {"subdl": "ouswisflix-emulator-subdl-stand-in-not-real", "subsource": "ouswisflix-emulator-subsource-stand-in-not-real"}
FAIL = {"who": set(), "code": 429}
def sub_zip():
    # (a line every 4 s for the first 20 minutes: whenever the test chooses it, a line comes on screen soon)
    srt = "".join("%d\n%02d:%02d:%02d,000 --> %02d:%02d:%02d,500\nترجمة عربية تجريبية من الاختبار %d\n\n" % (i + 1, (4 * i + 1) // 3600, (4 * i + 1) // 60 % 60, (4 * i + 1) % 60, (4 * i + 4) // 3600, (4 * i + 4) // 60 % 60, (4 * i + 4) % 60, i + 1) for i in range(300))
    b = io.BytesIO()
    with zipfile.ZipFile(b, "w", zipfile.ZIP_STORED) as z: z.writestr("Mock.Arabic.S01E02.srt", srt.encode("utf-8"))
    return b.getvalue()
AR = "٠١٢٣٤٥٦٧٨٩"
def ar(n): return "".join(AR[int(d)] for d in str(n))

def tail_json(prompt):
    """the list the app puts after the last blank line of its question"""
    try: return json.loads(prompt.rsplit("\n\n", 1)[-1])
    except Exception: return None

def answer(prompt):
    prompt = prompt.split("\n\nReply with valid JSON only", 1)[0]   # (the chain's words for the others: the question as Gemini gets it)
    if prompt.startswith("You translate film, TV and anime subtitles"):
        lines = tail_json(prompt) or []
        return "subtitles", json.dumps(["سطر مترجم تجريبي " + ar(i + 1) for i in range(len(lines))], ensure_ascii=False)
    if "For every one, reply with: i; name:" in prompt:
        cs = tail_json(prompt) or []
        return "story names", json.dumps({"characters": [{"i": c.get("i", k), "name": "شخصية تجريبية " + ar(k + 1), "actor": "ممثل تجريبي " + ar(k + 1),
                                                          "bio": "تعريف تجريبي من الاختبار.", "tier": 1 if k == 0 else 2 if k < 4 else 3} for k, c in enumerate(cs)]}, ensure_ascii=False)
    if "Reply with two lists. first:" in prompt:
        cs = tail_json(prompt) or []; n = len(cs)
        kinds = ["friend", "enemy", "family", "key"]; labels = ["صديقان", "عدوّان", "أخوان", "رابط مهم"]
        links = [{"a": k, "b": k + 1, "kind": kinds[k % 4], "label": labels[k % 4], "season": 1, "episode": 1, "early": True} for k in range(min(n - 1, 6))] if n > 1 else []
        return "story bonds", json.dumps({"first": [{"i": k, "season": 1, "episode": 1} for k in range(n)], "links": links}, ensure_ascii=False)
    if prompt.startswith("You translate TV guide (EPG) programme titles"):
        texts = tail_json(prompt) or []
        return "guide texts", json.dumps(["برنامج مترجم تجريبي " + ar(i + 1) for i in range(len(texts))], ensure_ascii=False)
    if prompt.startswith("Translate this text from a film and TV catalogue"):
        return "a catalogue text", "نص عربي تجريبي من الاختبار"
    return "another question", "رد عربي تجريبي من الاختبار"

class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def send(self, code, obj):
        b = json.dumps(obj, ensure_ascii=False).encode()
        self.send_response(code); self.send_header("Content-Type", "application/json; charset=utf-8"); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
    def key_ok(self):
        if self.headers.get("x-goog-api-key", "") == KEY: return True
        print("gemini-mock: error: a request with another key (not the test's stand-in)", flush=True); return False
    def alt_of(self, path):
        for who, (chat, check) in ALT_PATH.items():
            if path in (chat, check): return who
        return None
    def alt_key_ok(self, who):
        if self.headers.get("Authorization", "") == "Bearer " + ALT[who]: return True
        print("gemini-mock: error: a %s request with another key (not the test's stand-in)" % who, flush=True); return False
    def send_zip(self):
        b = sub_zip(); self.send_response(200); self.send_header("Content-Type", "application/zip"); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
    def subs(self):
        """SubDL's and Subsource's stand-ins (asked by the server's copy with their stand-in keys); None: not theirs"""
        u = urlparse(self.path); q = parse_qs(u.query)
        if u.path.startswith("/nosub/"): print("gemini-mock: no such subtitle file (as the test wants): %s" % u.path[7:], flush=True); return self.send(404, {"error": "not found"}) or True
        if u.path.startswith("/emptysub/"):   # (a file that comes in (200) but has no line to show in it)
            b = "<html><body>not a subtitle</body></html>\n".encode(); print("gemini-mock: a subtitle file with nothing to show in it sent", flush=True)
            self.send_response(200); self.send_header("Content-Type", "text/plain; charset=utf-8"); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b); return True
        if u.path.startswith("/subfile/"):
            if q.get("api_key", [""])[0]: print("gemini-mock: error: a subtitle file asked with the SubDL key in its address (the server didn't take it out)", flush=True)
            print("gemini-mock: subtitle file sent (%s)" % u.path[9:], flush=True); self.send_zip(); return True
        if u.path == "/subdl/api/v1/subtitles":
            if q.get("api_key", [""])[0] != SUBKEY["subdl"]: print("gemini-mock: error: a SubDL request with another key", flush=True); return self.send(200, {"status": False, "error": "invalid api key"}) or True
            host = "http://10.0.2.2:%d" % PORT; k = SUBKEY["subdl"]
            fn = q.get("film_name", [""])[0]; tm = q.get("tmdb_id", [""])[0]
            print("gemini-mock: subdl: the list answered (%s%s)" % (q.get("type", ["?"])[0], (", by name \"%s\" %s" % (fn, q.get("year", [""])[0])) if fn else (", by TMDB %s" % tm) if tm else ""), flush=True)
            res = [{"imdb_id": "tt0903747", "tmdb_id": 1396, "type": "tv", "name": fn, "year": int(q.get("year", ["2023"])[0] or 2023)}] if (fn or tm) else []   # (by name: the work it found, with its IMDb number, as SubDL says it)
            return self.send(200, {"status": True, "results": res, "subtitles": [
                {"release_name": "Mock Arabic Release", "name": "mock", "lang": "arabic", "language": "AR", "url": host + "/subfile/subdl-ar.zip?api_key=" + k},
                {"release_name": "Mock English Release", "name": "mock", "lang": "english", "language": "EN", "url": host + "/subfile/subdl-en.zip?api_key=" + k}]}) or True
        if u.path.startswith("/subsource/api/v1/"):
            if self.headers.get("X-API-Key", "") != SUBKEY["subsource"]: print("gemini-mock: error: a Subsource request with another key", flush=True); return self.send(401, {"message": "invalid key"}) or True
            rest = u.path[len("/subsource/api/v1/"):]
            if rest == "movies/search": print("gemini-mock: subsource: the search answered", flush=True); return self.send(200, {"data": [{"movieId": 4242, "title": "Mock"}]}) or True
            if rest == "subtitles": print("gemini-mock: subsource: the list answered", flush=True); return self.send(200, {"data": [{"subtitleId": "9001", "language": "arabic", "releaseInfo": "Mock Arabic Release S01E02", "files": 1}]}) or True
            if rest == "subtitles/9001/download": print("gemini-mock: subsource: the file sent", flush=True); self.send_zip(); return True
            return self.send(404, {"message": "not found"}) or True
        return None
    def do_GET(self):
        if self.subs(): return
        if self.path.startswith("/tmdb-not-to-be-called"):   # (OUSWISFLIX: the Arabic store's test: a TV with no TMDB key asks TMDB nothing)
            print("gemini-mock: error: TMDB was called in a run with no TMDB key (%s)" % self.path.split("?")[0], flush=True); return self.send(404, {})
        if self.path.startswith("/both/"):   # (OUSWISFLIX: an addon that takes TMDB and IMDb ids, as Aradeb: nothing for the TMDB id, one stream for the IMDb one)
            if self.path == "/both/manifest.json": return self.send(200, {"id": "ox.test.both", "version": "1.0.0", "name": "Both ids", "types": ["movie", "series"], "catalogs": [], "resources": ["stream"], "idPrefixes": ["tt", "tmdb"]})
            ask = self.path.split("/stream/", 1)[-1]; print("gemini-mock: both: asked %s" % ask, flush=True)
            if "/tt30460310" in self.path: return self.send(200, {"streams": [{"name": "Both ids", "title": "Spider-Noir S01E01 1080p", "url": "https://archive.org/download/BigBuckBunny_124/Content/big_buck_bunny_720p_surround.mp4"}]})
            return self.send(200, {"streams": []})
        if self.path.startswith("/mock/fail"):
            from urllib.parse import urlparse, parse_qs
            q = parse_qs(urlparse(self.path).query); FAIL["who"] = set(w for w in ",".join(q.get("who", [""])).split(",") if w); FAIL["code"] = int(q.get("code", ["429"])[0])
            print("gemini-mock: failing now: %s (%d)" % (",".join(sorted(FAIL["who"])) or "none", FAIL["code"]), flush=True); return self.send(200, {"ok": True})
        who = self.alt_of(self.path)
        if who:
            if self.headers.get("Authorization", "") != "Bearer " + ALT[who]: print("gemini-mock: %s: a key refused" % who, flush=True); return self.send(401, {"error": {"message": "Invalid API Key"}})
            print("gemini-mock: %s: the key checked" % who, flush=True); return self.send(200, {"data": []})
        if self.headers.get("x-goog-api-key", "") != REFUSED and not self.key_ok(): return self.send(403, {"error": {"message": "not the test's key"}})   # (the test's old key: taken when it is put, as it was then)
        if self.path.startswith("/v1beta/models"): print("gemini-mock: the key checked", flush=True); return self.send(200, {"models": [{"name": "models/gemini-2.5-flash-lite"}]})
        self.send(404, {"error": {"message": "not found"}})
    def do_POST(self):
        n = int(self.headers.get("Content-Length", "0") or 0); body = self.rfile.read(n)
        who = self.alt_of(self.path)
        if who:
            if not self.alt_key_ok(who): return self.send(401, {"error": {"message": "Invalid API Key"}})
            try: rq = json.loads(body); prompt = [m for m in rq["messages"] if m["role"] == "user"][0]["content"]; model = rq.get("model", "?")
            except Exception: return self.send(400, {"error": {"message": "no question"}})
            if who in FAIL["who"]: print("gemini-mock: %s: made to fail (%d)" % (who, FAIL["code"]), flush=True); return self.send(FAIL["code"], {"error": {"message": "Rate limit reached (made to fail by the test)"}})
            kind, text = answer(prompt)
            if who == "openrouter" and text[:1] in "[{": text = "```json\n" + text + "\n```"   # (an answer in code fences, as some models give: the chain takes it out)
            print("gemini-mock: %s: %s answered (%s)" % (who, kind, model), flush=True)
            return self.send(200, {"choices": [{"index": 0, "message": {"role": "assistant", "content": text}, "finish_reason": "stop"}]})
        if self.headers.get("x-goog-api-key", "") == REFUSED: print("gemini-mock: the refused key asked: API_KEY_INVALID", flush=True); return self.send(400, {"error": {"code": 400, "message": "API key not valid. Please pass a valid API key.", "status": "INVALID_ARGUMENT", "details": [{"reason": "API_KEY_INVALID"}]}})
        if not self.key_ok(): return self.send(403, {"error": {"message": "not the test's key"}})
        if "gemini" in FAIL["who"]: print("gemini-mock: gemini: made to fail (%d)" % FAIL["code"], flush=True); return self.send(FAIL["code"], {"error": {"code": FAIL["code"], "message": "Resource has been exhausted (made to fail by the test)", "status": "RESOURCE_EXHAUSTED"}})
        if not (self.path.startswith("/v1beta/models/") and self.path.endswith(":generateContent")): return self.send(404, {"error": {"message": "not found"}})
        try: prompt = json.loads(body)["contents"][0]["parts"][0]["text"]
        except Exception: return self.send(400, {"error": {"message": "no question"}})
        kind, text = answer(prompt)
        print("gemini-mock: %s answered (%s)" % (kind, self.path[len("/v1beta/models/"):-len(":generateContent")]), flush=True)
        self.send(200, {"candidates": [{"content": {"parts": [{"text": text}], "role": "model"}, "finishReason": "STOP"}]})

print("gemini-mock: on port %d" % PORT, flush=True)
ThreadingHTTPServer(("0.0.0.0", PORT), H).serve_forever()
