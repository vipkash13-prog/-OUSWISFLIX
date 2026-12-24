#!/usr/bin/env python3
"""OUSWISFLIX: the emulator test's stand-in for Gemini, so no test ever spends the owner's key or its daily allowance.
The emulator's build asks here (tools/build.sh SB_GEMINI_TESTBUILD) with a stand-in key; this answers each kind of
question the app asks with made-up Arabic replies in the shape Gemini gives: a catalogue text's translation
(core/mtrans.c), subtitle lines one for one (core/subtrfmt.c), Live TV's guide texts (core/xtguide.c), and Story World's names and bonds (core/storyfmt.c).
Each request is logged (its kind only); one with any other key is logged as an error.
Usage: gemini-mock.py <port>"""
import json, sys
from http.server import ThreadingHTTPServer, BaseHTTPRequestHandler

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 8091
KEY = "ouswisflix-emulator-stand-in-key-not-real"
AR = "٠١٢٣٤٥٦٧٨٩"
def ar(n): return "".join(AR[int(d)] for d in str(n))

def tail_json(prompt):
    """the list the app puts after the last blank line of its question"""
    try: return json.loads(prompt.rsplit("\n\n", 1)[-1])
    except Exception: return None

def answer(prompt):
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
    def do_GET(self):
        if not self.key_ok(): return self.send(403, {"error": {"message": "not the test's key"}})
        if self.path.startswith("/v1beta/models"): print("gemini-mock: the key checked", flush=True); return self.send(200, {"models": [{"name": "models/gemini-2.5-flash-lite"}]})
        self.send(404, {"error": {"message": "not found"}})
    def do_POST(self):
        n = int(self.headers.get("Content-Length", "0") or 0); body = self.rfile.read(n)
        if not self.key_ok(): return self.send(403, {"error": {"message": "not the test's key"}})
        if not (self.path.startswith("/v1beta/models/") and self.path.endswith(":generateContent")): return self.send(404, {"error": {"message": "not found"}})
        try: prompt = json.loads(body)["contents"][0]["parts"][0]["text"]
        except Exception: return self.send(400, {"error": {"message": "no question"}})
        kind, text = answer(prompt)
        print("gemini-mock: %s answered (%s)" % (kind, self.path[len("/v1beta/models/"):-len(":generateContent")]), flush=True)
        self.send(200, {"candidates": [{"content": {"parts": [{"text": text}], "role": "model"}, "finishReason": "STOP"}]})

print("gemini-mock: on port %d" % PORT, flush=True)
ThreadingHTTPServer(("0.0.0.0", PORT), H).serve_forever()
