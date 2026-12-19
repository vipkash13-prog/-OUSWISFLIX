#!/usr/bin/env python3
"""OUSWISFLIX: a stand-in Xtream Codes server for the emulator test (made-up account, made-up channels; no real content).
Answers player_api.php (the account, its categories, channels, films, series, the guide) and the stream addresses with a
short test picture made by ffmpeg (or, without ffmpeg, a redirect to the test film the other steps play).
Usage: xtream-mock.py <port> <work-dir>"""
import base64, json, os, subprocess, sys, time
from http.server import ThreadingHTTPServer, BaseHTTPRequestHandler
from urllib.parse import urlparse, parse_qs

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 8089
WORK = sys.argv[2] if len(sys.argv) > 2 else "/tmp/xtmock"
USER, PASS = "demo", "demo"
FALLBACK = "https://archive.org/download/BigBuckBunny_124/Content/big_buck_bunny_720p_surround.mp4"
os.makedirs(WORK, exist_ok=True)
CLIP = os.path.join(WORK, "clip.ts")
if not os.path.exists(CLIP):
    try:
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "lavfi", "-i", "testsrc2=size=1280x720:rate=25", "-f", "lavfi", "-i", "sine=frequency=440",
                        "-t", "90", "-c:v", "libx264", "-preset", "ultrafast", "-crf", "34", "-pix_fmt", "yuv420p", "-c:a", "aac", "-f", "mpegts", CLIP], check=True, timeout=240)
    except Exception as e:
        print("mock: no ffmpeg clip (%s), streams redirect to the test film" % e, flush=True)

CATS = [("1", "رياضة", 84), ("2", "أخبار", 46), ("3", "أفلام", 112), ("4", "مسلسلات", 90), ("5", "أطفال", 38), ("6", "دينية", 22), ("7", "منوعات", 54), ("9", "للكبار +18", 6)]
FIRST = {"1": [("رياضة ١ HD", "استوديو التحليل"), ("رياضة ٢ 4K", "الهلال × النصر · الشوط الثاني"), ("رياضة ٣", "الدوري الإنجليزي"), ("كأس HD", "ملخص الجولة"),
               ("ملاعب", "تنس · نصف النهائي"), ("رياضة ٦", "سباق السيارات"), ("بطولات", "إعادة المباراة")],
         "2": [("أخبار ٢٤", "نشرة المساء")], "5": [("طيور الأطفال", "رسوم متحركة")], "4": [("دراما HD", "مسلسل الليل")], "3": [("سينما ١", "فيلم السهرة")]}
channels, num = [], 101
for cid, name, n in CATS:
    first = FIRST.get(cid, [])
    for i in range(n):
        nm = first[i][0] if i < len(first) else "%s %d" % (name, i + 1)
        channels.append({"num": num, "name": nm, "stream_type": "live", "stream_id": 1000 + num, "stream_icon": "", "epg_channel_id": "ch%d" % num,
                         "added": "1700000000", "category_id": cid, "tv_archive": 0, "_prog": first[i][1] if i < len(first) else "%s · بث مباشر" % name})
        num += 1
POSTER = ["https://image.tmdb.org/t/p/w342/qJ2tW6WMUDux911r6m7haRef0WH.jpg", "https://image.tmdb.org/t/p/w342/8Gxv8gSFCU0XGDykEGv7zR1n2ua.jpg",
          "https://image.tmdb.org/t/p/w342/1pdfLvkbY9ohJlCjQH2CZjjYVvJ.jpg", "https://image.tmdb.org/t/p/w342/d5NXSklXo0qyIYkgV94XAgMIckC.jpg"]
VCATS = [("11", "أفلام عربية"), ("12", "أفلام أجنبية"), ("13", "أفلام أطفال")]
SCATS = [("21", "مسلسلات خليجية"), ("22", "مسلسلات أجنبية")]
films = [{"num": i + 1, "name": "فيلم تجريبي %d" % (i + 1), "stream_id": 5000 + i, "stream_icon": POSTER[i % 4], "rating": "7.%d" % (i % 9), "added": str(1700000000 + i * 3600),
          "category_id": VCATS[i % 3][0], "container_extension": "mp4", "releasedate": "2024-01-01"} for i in range(30)]
series = [{"num": i + 1, "name": "مسلسل تجريبي %d" % (i + 1), "series_id": 7000 + i, "cover": POSTER[(i + 1) % 4], "rating": "8.%d" % (i % 9), "last_modified": str(1700000000 + i * 3600),
           "category_id": SCATS[i % 2][0], "releaseDate": "2023-05-01", "plot": "قصة تجريبية للاختبار."} for i in range(12)]

def b64(s): return base64.b64encode(s.encode()).decode()
def epg(sid):
    ch = next((c for c in channels if c["stream_id"] == sid), None)
    now = int(time.time()); start = now - now % 1800 - 1800 * 2; out = []
    titles = [ch["_prog"] if ch else "برنامج", "الاستوديو التحليلي", "ملخص الجولة", "نشرة الأخبار", "برنامج الليلة", "فيلم السهرة"]
    for k in range(8):
        st = start + k * 3000; title = titles[0] if st <= now < st + 3000 else titles[(k % 5) + 1]
        out.append({"id": str(k), "title": b64(title), "description": b64("قمة الجولة الخامسة عشرة من الدوري، بث مباشر مع التحليل بعد المباراة." if title == titles[0] else "وصف البرنامج."),
                    "start_timestamp": str(st), "stop_timestamp": str(st + 3000), "start": "", "end": ""})
    return {"epg_listings": out}

class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def send_json(self, o, code=200):
        b = json.dumps(o, ensure_ascii=False).encode(); self.send_response(code); self.send_header("Content-Type", "application/json"); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
    def do_GET(self):
        u = urlparse(self.path); q = {k: v[0] for k, v in parse_qs(u.query).items()}
        if u.path.endswith("/player_api.php"):
            if q.get("username") != USER or q.get("password") != PASS:
                return self.send_json({"user_info": {"auth": 0}})
            a = q.get("action", "")
            if not a:
                return self.send_json({"user_info": {"username": USER, "auth": 1, "status": "Active", "exp_date": str(int(time.time()) + 23 * 86400), "active_cons": "1", "max_connections": "2"}, "server_info": {"url": "mock"}})
            if a == "get_live_categories": return self.send_json([{"category_id": c, "category_name": n, "parent_id": 0} for c, n, _ in CATS])
            if a == "get_live_streams": return self.send_json([{k: v for k, v in c.items() if not k.startswith("_")} for c in channels])
            if a == "get_vod_categories": return self.send_json([{"category_id": c, "category_name": n, "parent_id": 0} for c, n in VCATS])
            if a == "get_vod_streams": return self.send_json(films)
            if a == "get_series_categories": return self.send_json([{"category_id": c, "category_name": n, "parent_id": 0} for c, n in SCATS])
            if a == "get_series": return self.send_json(series)
            if a == "get_short_epg": return self.send_json(epg(int(q.get("stream_id", "0"))))
            if a == "get_vod_info":
                f = next((x for x in films if x["stream_id"] == int(q.get("vod_id", "0"))), films[0])
                return self.send_json({"info": {"name": f["name"], "plot": "قصة الفيلم التجريبي.", "cover_big": f["stream_icon"], "genre": "دراما, مغامرة", "releasedate": "2024-01-01", "duration_secs": 5400, "rating": f["rating"]},
                                       "movie_data": {"stream_id": f["stream_id"], "name": f["name"], "container_extension": "mp4"}})
            if a == "get_series_info":
                s = next((x for x in series if x["series_id"] == int(q.get("series_id", "0"))), series[0])
                eps = {"1": [{"id": str(9000 + e), "episode_num": e, "title": "الحلقة %d" % e, "container_extension": "mp4", "season": 1, "info": {"plot": "حلقة تجريبية.", "duration_secs": 2700}} for e in range(1, 7)]}
                return self.send_json({"info": {"name": s["name"], "cover": s["cover"], "plot": s["plot"], "genre": "دراما", "releaseDate": "2023-05-01", "rating": s["rating"]}, "episodes": eps, "seasons": []})
            return self.send_json([])
        parts = u.path.strip("/").split("/")
        if len(parts) == 4 and parts[0] in ("live", "movie", "series") and parts[1] == USER and parts[2] == PASS:
            if os.path.exists(CLIP) and parts[0] == "live":
                size = os.path.getsize(CLIP); self.send_response(200); self.send_header("Content-Type", "video/mp2t"); self.send_header("Content-Length", str(size)); self.end_headers()
                with open(CLIP, "rb") as fh:
                    try:
                        while True:
                            b = fh.read(65536)
                            if not b: break
                            self.wfile.write(b)
                    except Exception: pass
                return
            self.send_response(302); self.send_header("Location", FALLBACK); self.end_headers(); return
        self.send_response(404); self.end_headers()

print("mock: Xtream stand-in on port %d (%d channels)" % (PORT, len(channels)), flush=True)
ThreadingHTTPServer(("0.0.0.0", PORT), H).serve_forever()
