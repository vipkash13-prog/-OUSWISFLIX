#!/usr/bin/env python3
"""OUSWISFLIX: a stand-in Xtream Codes server for the emulator test (made-up account, made-up channels; no real content).
As big as the owner's real account (57,000 channels, 187,000 films, 51,000 series, 925 categories), so a list read on
the screen's thread shows up as a frozen screen in the test.
Answers player_api.php (the account, its categories, channels, films, series, the guide) and the stream addresses with a
short test picture made by ffmpeg (or, without ffmpeg, a redirect to the test film the other steps play).
Usage: xtream-mock.py <port> <work-dir>"""
import base64, gzip, json, os, subprocess, sys, time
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
FIRST = {"1": [("8K: SP\u26bd\ufe0fRTS 1 HD Premium", "استوديو التحليل"), ("رياضة ٢ 4K", "الهلال × النصر · الشوط الثاني"), ("\U0001d412\U0001d40f\U0001d40e\U0001d411\U0001d413\U0001d412 3", "الدوري الإنجليزي"), ("كأس HD", "ملخص الجولة"),
               ("ملاعب", "تنس · نصف النهائي"), ("رياضة ٦", "سباق السيارات"), ("بطولات", "إعادة المباراة"),
               ("AR | بطولات", "إعادة المباراة"), ("بطولات", "إعادة المباراة")],   # (the same name twice more: backups, all shown)
         "2": [("أخبار ٢٤", "نشرة المساء")], "5": [("طيور الأطفال", "رسوم متحركة")], "4": [("دراما HD", "مسلسل الليل")], "3": [("سينما ١", "فيلم السهرة")]}
channels, num = [], 101
for cid, name, n in CATS:
    first = FIRST.get(cid, [])
    for i in range(n):
        nm = first[i][0] if i < len(first) else "%s %d" % (name, i + 1)
        channels.append({"num": num, "name": nm, "stream_type": "live", "stream_id": 1000 + num, "stream_icon": "", "epg_channel_id": "ch%d" % num,
                         "added": "1700000000", "category_id": cid, "tv_archive": 0, "_prog": first[i][1] if i < len(first) else "%s · بث مباشر" % name})
        num += 1
# the rest, up to the real account's size: 292 more live categories
N_LIVE, N_VOD, N_SER = 57000, 187000, 51000
LCATS = [(str(100 + k), "باقة %d" % (k + 1)) for k in range(292)]
# a few named by their country, as real accounts write them (the categories shown: whole countries at once), and Arabic
# ones with English names that are never hidden by themselves
for k, n in {1: "NL | Sport", 2: "NL | Film", 3: "|NL| Kids", 4: "UK: News", 5: "AR | OSN", 6: "beIN SPORTS AR", 7: "Shahid VIP", 8: "MBC"}.items():
    LCATS[k] = (LCATS[k][0], n)
FIRST_LC = len(channels)  # the channels before this one answer the short guide request; the rest have only the full guide
for k, (cid, cname) in enumerate(LCATS):
    left = N_LIVE - len(channels); n = left // (len(LCATS) - k)
    for i in range(n):
        nm = ("8K: SPORTS %d HD" % (i + 1)) if k == 0 else ("Oranje %d HD" % num) if k in (1, 2, 3) else ("UK: News %d HD" % num) if k == 4 else "Channel %d" % num
        channels.append({"num": num, "name": nm, "stream_type": "live", "stream_id": 1000 + num, "stream_icon": "", "epg_channel_id": "" if k == 4 else "c%d" % num, "_k": k,
                         "added": "1700000000", "category_id": cid, "custom_sid": "", "tv_archive": 0, "direct_source": "", "tv_archive_duration": 0, "_prog": "%s · بث مباشر" % cname})
        num += 1
POSTER = ["https://image.tmdb.org/t/p/w342/qJ2tW6WMUDux911r6m7haRef0WH.jpg", "https://image.tmdb.org/t/p/w342/8Gxv8gSFCU0XGDykEGv7zR1n2ua.jpg",
          "https://image.tmdb.org/t/p/w342/1pdfLvkbY9ohJlCjQH2CZjjYVvJ.jpg", "https://image.tmdb.org/t/p/w342/d5NXSklXo0qyIYkgV94XAgMIckC.jpg"]
VCATS = [("11", "أفلام عربية"), ("12", "أفلام أجنبية"), ("13", "أفلام أطفال")] + [(str(1000 + k), "أفلام %d" % (k + 1)) for k in range(397)]
SCATS = [("21", "مسلسلات خليجية"), ("22", "مسلسلات أجنبية")] + [(str(3000 + k), "مسلسلات %d" % (k + 1)) for k in range(223)]
films = [{"num": i + 1, "name": "فيلم تجريبي %d" % (i + 1), "stream_id": 5000 + i, "stream_icon": POSTER[i % 4], "rating": "7.%d" % (i % 9), "added": str(1700000000 + i * 3600),
          "category_id": VCATS[i % 3][0], "container_extension": "mp4", "releasedate": "2024-01-01"} for i in range(30)]
films += [{"num": i + 1, "name": "Film %d (%d)" % (i + 1, 1990 + i % 35), "stream_type": "movie", "stream_id": 5000 + i, "stream_icon": POSTER[i % 4], "rating": "%d.%d" % (5 + i % 4, i % 10), "rating_5based": 3.5,
           "added": str(1600000000 + i * 60), "is_adult": 0, "category_id": VCATS[3 + i % 397][0], "category_ids": [int(VCATS[3 + i % 397][0])], "container_extension": "mkv" if i % 3 else "mp4",
           "custom_sid": "", "direct_source": "", "releasedate": "%d-05-01" % (1990 + i % 35)} for i in range(30, N_VOD)]
series = [{"num": i + 1, "name": "مسلسل تجريبي %d" % (i + 1), "series_id": 7000 + i, "cover": POSTER[(i + 1) % 4], "rating": "8.%d" % (i % 9), "last_modified": str(1700000000 + i * 3600),
           "category_id": SCATS[i % 2][0], "releaseDate": "2023-05-01", "plot": "قصة تجريبية للاختبار."} for i in range(12)]
PLOT = "قصة طويلة لمسلسل تجريبي فيها أحداث كثيرة وشخصيات متعددة، تمتد على عدة مواسم مع تفاصيل تجعل حجم القائمة مثل حجم حساب حقيقي. " * 2
series += [{"num": i + 1, "name": "Series %d" % (i + 1), "series_id": 7000 + i, "cover": POSTER[i % 4], "plot": PLOT, "cast": "Actor One, Actor Two, Actor Three", "director": "Director Name",
            "genre": "Drama / Action", "releaseDate": "%d-01-01" % (2000 + i % 25), "last_modified": str(1600000000 + i * 60), "rating": "7.%d" % (i % 10), "rating_5based": 3.8,
            "backdrop_path": [POSTER[(i + 1) % 4]], "youtube_trailer": "", "episode_run_time": "45", "category_id": SCATS[2 + i % 223][0], "category_ids": [int(SCATS[2 + i % 223][0])]} for i in range(12, N_SER)]
FILM_BY_ID = {f["stream_id"]: f for f in films}
SER_BY_ID = {x["series_id"]: x for x in series}
CH_BY_ID = {c["stream_id"]: c for c in channels}
def dump(o): return json.dumps(o, ensure_ascii=False).encode()
LIVE_ALL = dump([{k: v for k, v in c.items() if not k.startswith("_")} for c in channels]); VOD_ALL = dump(films); SER_ALL = dump(series)
CAT_BODY = {}
def by_cat(kind, cid):
    k = (kind, cid)
    if k not in CAT_BODY:
        src = {"live": channels, "vod": films, "ser": series}[kind]
        CAT_BODY[k] = dump([{a: b for a, b in x.items() if not a.startswith("_")} for x in src if x["category_id"] == cid])
    return CAT_BODY[k]

def b64(s): return base64.b64encode(s.encode()).decode()
def epg(sid):
    ch = CH_BY_ID.get(sid)
    if not ch or ch.get("_k") is not None: return {"epg_listings": []}  # (the short request: nothing for these, the full guide has them)
    now = int(time.time()); start = now - now % 1800 - 1800 * 2; out = []
    titles = [ch["_prog"] if ch else "برنامج", "الاستوديو التحليلي", "ملخص الجولة", "نشرة الأخبار", "برنامج الليلة", "فيلم السهرة"]
    for k in range(8):
        st = start + k * 3000; title = titles[0] if st <= now < st + 3000 else titles[(k % 5) + 1]
        out.append({"id": str(k), "title": b64(title), "description": b64("قمة الجولة الخامسة عشرة من الدوري، بث مباشر مع التحليل بعد المباراة." if title == titles[0] else "وصف البرنامج."),
                    "start_timestamp": str(st), "stop_timestamp": str(st + 3000), "start": "", "end": ""})
    return {"epg_listings": out}

# the server's full guide (xmltv.php): the first 40 numbered categories' channels, 5 days of programmes (yesterday to
# three days ahead), as big as a real one (~80 MB); the UK channels found by their name only (no guide number). The
# account's own guide link (a .xml.gz): two more categories, by their guide number
def ts(t): return time.strftime("%Y%m%d%H%M%S +0000", time.gmtime(t))
def esc(x): return x.replace("&", "&amp;").replace("<", "&lt;")
DAY0 = int(time.time()) // 86400 * 86400 - 86400
GUIDE = os.path.join(WORK, "guide.xml"); EXTG = os.path.join(WORK, "ext.xml.gz")
TT = {"nl": ["Journaal", "Studio Sport: Ajax - PSV", "Geen uitzending", "Het weer"], "ar": ["مسلسل الليلة", "فيلم السهرة", "نشرة الأخبار"],
      "en": ["Match Day: Al Hilal vs Al Nassr", "World News", "Movie Night: The Matrix", "Geen uitzending", "Champions League Highlights"]}
def lang_of(k): return "nl" if k in (1, 2, 3) else "ar" if k == 5 else "en"
with open(GUIDE, "w") as g:
    g.write('<?xml version="1.0" encoding="UTF-8"?>\n<!DOCTYPE tv SYSTEM "xmltv.dtd">\n<tv generator-info-name="ouswisflix-test"><!-- a made-up guide for the test -->\n')
    chs = [c for c in channels if c.get("_k") is not None and c["_k"] < 40]
    for c in chs:
        cid = "news%d.uk" % c["num"] if c["_k"] == 4 else c["epg_channel_id"]; dn = "News %d" % c["num"] if c["_k"] == 4 else c["name"]
        g.write('<channel id="%s"><display-name lang="en">%s</display-name><icon src="http://10.0.2.2/x.png"/></channel>\n' % (cid, esc(dn)))
    for c in chs:
        cid = "news%d.uk" % c["num"] if c["_k"] == 4 else c["epg_channel_id"]; L = lang_of(c["_k"]); T = TT[L]
        g.write("".join('<programme start="%s" stop="%s" channel="%s"><title lang="%s">%s</title><desc lang="%s">%s %d &amp; more, part %d of the day.</desc></programme>\n'
                        % (ts(DAY0 + j * 10800), ts(DAY0 + j * 10800 + 10800), cid, L, esc(T[(j + c["num"]) % len(T)]), L, "Programma" if L == "nl" else "برنامج" if L == "ar" else "A programme", c["num"], j % 8 + 1) for j in range(40)))
    g.write("</tv>\n")
x = ['<tv>'] + ['<channel id="%s"><display-name>%s</display-name></channel>' % (c["epg_channel_id"], esc(c["name"])) for c in channels if c.get("_k") in (40, 41)]
x += ['<programme start="%s" stop="%s" channel="%s"><title>Late Show %d</title></programme>' % (ts(DAY0 + j * 7200), ts(DAY0 + j * 7200 + 7200), c["epg_channel_id"], j) for c in channels if c.get("_k") in (40, 41) for j in range(48)]
open(EXTG, "wb").write(gzip.compress(("\n".join(x + ['</tv>'])).encode()))
print("mock: the full guide %d MB (%d channels), the guide link %d KB" % (os.path.getsize(GUIDE) >> 20, len(chs), os.path.getsize(EXTG) >> 10), flush=True)

class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def send_json(self, o, code=200):
        b = o if isinstance(o, bytes) else dump(o); self.send_response(code); self.send_header("Content-Type", "application/json"); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
    def send_file(self, path, ct):
        size = os.path.getsize(path); self.send_response(200); self.send_header("Content-Type", ct); self.send_header("Content-Length", str(size)); self.end_headers()
        with open(path, "rb") as fh:
            try:
                while True:
                    b = fh.read(1 << 20)
                    if not b: break
                    self.wfile.write(b)
            except Exception: pass
    def do_GET(self):
        u = urlparse(self.path); q = {k: v[0] for k, v in parse_qs(u.query).items()}
        if u.path.endswith("/xmltv.php"):
            if q.get("username") != USER or q.get("password") != PASS: self.send_response(401); self.end_headers(); return
            print("mock: the full guide asked", flush=True); return self.send_file(GUIDE, "application/xml")
        if u.path == "/ext/guide.xml.gz": print("mock: the guide link asked", flush=True); return self.send_file(EXTG, "application/gzip")
        if u.path.endswith("/player_api.php"):
            if q.get("username") != USER or q.get("password") != PASS:
                return self.send_json({"user_info": {"auth": 0}})
            a = q.get("action", "")
            if not a:
                return self.send_json({"user_info": {"username": USER, "auth": 1, "status": "Active", "exp_date": str(int(time.time()) + 23 * 86400), "active_cons": "1", "max_connections": "1"}, "server_info": {"url": "mock"}})
            cid = q.get("category_id")
            if a == "get_live_categories": return self.send_json([{"category_id": c, "category_name": n, "parent_id": 0} for c, n, _ in CATS] + [{"category_id": c, "category_name": n, "parent_id": 0} for c, n in LCATS])
            if a == "get_live_streams": return self.send_json(by_cat("live", cid) if cid else LIVE_ALL)
            if a == "get_vod_categories": return self.send_json([{"category_id": c, "category_name": n, "parent_id": 0} for c, n in VCATS])
            if a == "get_vod_streams": print("mock: films asked%s" % (" (a category)" if cid else " (all of them)"), flush=True); return self.send_json(by_cat("vod", cid) if cid else VOD_ALL)
            if a == "get_series_categories": return self.send_json([{"category_id": c, "category_name": n, "parent_id": 0} for c, n in SCATS])
            if a == "get_series": print("mock: series asked%s" % (" (a category)" if cid else " (all of them)"), flush=True); return self.send_json(by_cat("ser", cid) if cid else SER_ALL)
            if a == "get_short_epg": return self.send_json(epg(int(q.get("stream_id", "0"))))
            if a == "get_vod_info":
                f = FILM_BY_ID.get(int(q.get("vod_id", "0")), films[0])
                return self.send_json({"info": {"name": f["name"], "plot": "قصة الفيلم التجريبي.", "cover_big": f["stream_icon"], "genre": "دراما, مغامرة", "releasedate": "2024-01-01", "duration_secs": 5400, "rating": f["rating"], "tmdb_id": "603"},
                                       "movie_data": {"stream_id": f["stream_id"], "name": f["name"], "container_extension": "mp4"}})
            if a == "get_series_info":
                s = SER_BY_ID.get(int(q.get("series_id", "0")), series[0])
                eps = {"1": [{"id": str(9000 + e), "episode_num": e, "title": "الحلقة %d" % e, "container_extension": "mp4", "season": 1, "info": {"plot": "حلقة تجريبية.", "duration_secs": 2700}} for e in range(1, 7)]}
                return self.send_json({"info": {"name": s["name"], "cover": s["cover"], "plot": s["plot"], "genre": "دراما", "releaseDate": "2023-05-01", "rating": s["rating"], "tmdb": "1396"}, "episodes": eps, "seasons": []})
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

print("mock: Xtream stand-in on port %d (%d channels, %d films, %d series, %d categories; whole lists %d, %d and %d MB)" % (PORT, len(channels), len(films), len(series), len(CATS) + len(LCATS) + len(VCATS) + len(SCATS),
      len(LIVE_ALL) >> 20, len(VOD_ALL) >> 20, len(SER_ALL) >> 20), flush=True)
ThreadingHTTPServer(("0.0.0.0", PORT), H).serve_forever()
