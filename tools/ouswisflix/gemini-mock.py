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
Usage: gemini-mock.py <port>"""
import json, sys
from http.server import ThreadingHTTPServer, BaseHTTPRequestHandler

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 8091
KEY = "ouswisflix-emulator-stand-in-key-not-real"
ALT = {"groq": "ouswisflix-emulator-groq-stand-in-not-real", "openrouter": "ouswisflix-emulator-openrouter-stand-in-not-real",
       "deepseek": "ouswisflix-emulator-deepseek-typed-on-the-phone"}
ALT_PATH = {"groq": ("/groq/openai/v1/chat/completions", "/groq/openai/v1/models"), "openrouter": ("/openrouter/api/v1/chat/completions", "/openrouter/api/v1/key"),
            "deepseek": ("/deepseek/chat/completions", "/deepseek/models")}
FAIL = {"who": set(), "code": 429}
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
    def do_GET(self):
        if self.path.startswith("/tmdb-not-to-be-called"):   # (OUSWISFLIX: the Arabic store's test: a TV with no TMDB key asks TMDB nothing)
            print("gemini-mock: error: TMDB was called in a run with no TMDB key (%s)" % self.path.split("?")[0], flush=True); return self.send(404, {})
        if self.path.startswith("/mock/fail"):
            from urllib.parse import urlparse, parse_qs
            q = parse_qs(urlparse(self.path).query); FAIL["who"] = set(w for w in ",".join(q.get("who", [""])).split(",") if w); FAIL["code"] = int(q.get("code", ["429"])[0])
            print("gemini-mock: failing now: %s (%d)" % (",".join(sorted(FAIL["who"])) or "none", FAIL["code"]), flush=True); return self.send(200, {"ok": True})
        who = self.alt_of(self.path)
        if who:
            if self.headers.get("Authorization", "") != "Bearer " + ALT[who]: print("gemini-mock: %s: a key refused" % who, flush=True); return self.send(401, {"error": {"message": "Invalid API Key"}})
            print("gemini-mock: %s: the key checked" % who, flush=True); return self.send(200, {"data": []})
        if not self.key_ok(): return self.send(403, {"error": {"message": "not the test's key"}})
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
