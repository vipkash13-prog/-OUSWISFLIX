#!/usr/bin/env python3
"""OUSWISFLIX (tests only): Stremio's own server stood in for, with a test account, for the emulator
(SB_STREMIO_API=http://10.0.2.2:<port>, SB_TEST_SIGNIN=1): its addon list read and written as the app does
(addonCollectionGet / addonCollectionSet), kept in a file the test reads. Never a real account.
  stremio-mock.py <port> <state.json>    GET /state: the list now; POST /fail-get?on=1: reading the list fails"""
import json, sys, os, threading, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, parse_qs
PORT, STATE = int(sys.argv[1]), sys.argv[2]
LOCK = threading.Lock(); FAIL = {"get": False}; SETS = {"n": 0}
def entry(url, mid, name, protected=False):
    return {"transportUrl": url, "transportName": "http", "manifest": {"id": mid, "name": name, "version": "1.0.0", "resources": ["stream"], "types": ["movie"], "catalogs": []},
            "flags": {"official": True, "protected": True} if protected else {}}
if not os.path.exists(STATE):
    json.dump([entry("https://v3-cinemeta.strem.io/manifest.json", "com.linvo.cinemeta", "Cinemeta", True),
               entry("http://10.0.2.2:9/keep-a/manifest.json", "test.keep.a", "Keep A"),
               entry("http://10.0.2.2:9/keep-b/manifest.json", "test.keep.b", "Keep B")], open(STATE, "w"))
# MOCK_LIB=1: the test account has watched these (its library: datastoreMeta / datastoreGet, as Stremio answers them),
# films and series of every kind, for the Private Cinema's stars and moods (emu-test.sh cinacctwalk)
LIB = {}
if os.environ.get("MOCK_LIB"):
    for i, (iid, ty, nm) in enumerate([("tt0120338", "movie", "Titanic"), ("tt3783958", "movie", "La La Land"), ("tt1375666", "movie", "Inception"),
                                       ("tt0167260", "movie", "The Lord of the Rings: The Return of the King"), ("tt15239678", "movie", "Dune: Part Two"),
                                       ("tt0944947", "series", "Game of Thrones"), ("tt10850932", "series", "Crash Landing on You"), ("tt0903747", "series", "Breaking Bad")]):
        t = time.strftime("%Y-%m-%dT%H:%M:%S.000Z", time.gmtime(time.time() - (8 - i) * 60))   # (watched in the last minutes, the newest last: this month's, for the harvest, even just after midnight)
        LIB[iid] = {"_id": iid, "type": ty, "name": nm, "poster": "", "removed": False, "temp": False, "_ctime": t, "_mtime": t,
                    "state": {"timesWatched": 1, "flaggedWatched": 1, "lastWatched": t, "timeWatched": 6000000, "overallTimeWatched": 6000000, "duration": 6000000, "video_id": iid, "watched": "", "noNotif": False, "season": 0, "episode": 0, "timeOffset": 0}}
class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def send(self, code, obj):
        b = json.dumps(obj).encode(); self.send_response(code); self.send_header("Content-Type", "application/json"); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
    def do_GET(self):
        if urlparse(self.path).path == "/state":
            with LOCK: self.send(200, {"addons": json.load(open(STATE)), "sets": SETS["n"]}); return
        self.send(404, {})
    def do_POST(self):
        u = urlparse(self.path); n = int(self.headers.get("Content-Length") or 0); body = self.rfile.read(n) if n else b"{}"
        if u.path == "/fail-get": FAIL["get"] = parse_qs(u.query).get("on", ["0"])[0] == "1"; print("mock: reading the list fails:", FAIL["get"], flush=True); self.send(200, {}); return
        try: req = json.loads(body or b"{}")
        except Exception: req = {}
        m = u.path.rsplit("/", 1)[-1]; print("mock: POST", m, flush=True)
        if m in ("addonCollectionGet",):
            if FAIL["get"]: self.send(500, {"error": {"message": "stand-in: down"}}); return
            with LOCK: self.send(200, {"result": {"addons": json.load(open(STATE)), "lastModified": "2026-01-01T00:00:00.000Z"}}); return
        if m == "addonCollectionSet":
            if req.get("authKey") != "test-auth-key-not-real" or not isinstance(req.get("addons"), list): self.send(200, {"error": {"message": "bad request"}}); return
            with LOCK: json.dump(req["addons"], open(STATE, "w")); SETS["n"] += 1
            print("mock: the list written:", len(req["addons"]), "addons", flush=True); self.send(200, {"result": {"success": True}}); return
        if m == "getUser": self.send(200, {"result": {"_id": "testuser0000", "email": "tester@example.invalid"}}); return
        if m == "datastoreMeta" and req.get("collection") == "libraryItem": self.send(200, {"result": [[k, v["_mtime"]] for k, v in LIB.items()]}); return
        if m == "datastoreGet" and req.get("collection") == "libraryItem":
            ids = req.get("ids") or []; self.send(200, {"result": [LIB[i] for i in ids if i in LIB] if ids else ([] if not req.get("all") else list(LIB.values()))}); return
        if m in ("datastoreGet", "datastoreMeta"): self.send(200, {"result": []}); return
        self.send(200, {"result": {"success": True}})
ThreadingHTTPServer(("0.0.0.0", PORT), H).serve_forever()
