#!/usr/bin/env python3
"""OUSWISFLIX: stand-in stream addons for the emulator's debrid sources test (made-up addons, no account, no key):
thirty plain addons answering at once with 40 streams each (1,200 in all: past the sheet's 1,000), then three debrid
ones answering a few seconds later, in the shape of the real ones (the names, the manifests' forms, a long sealed
setup in one's address, a key-like setup with "|" in another's, an infoHash beside a debrid link):
  StremThru Torz, Store | RD, Torrentio RD
Every stream plays the same public test film. Each request is logged.
Usage: stream-mock.py <port> <list-file>"""
import base64, json, sys, time
from http.server import ThreadingHTTPServer, BaseHTTPRequestHandler

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 8095
LIST = sys.argv[2] if len(sys.argv) > 2 else "/tmp/ox-streams.json"
BASE = "http://10.0.2.2:%d" % PORT
FILM = "https://archive.org/download/BigBuckBunny_124/Content/big_buck_bunny_720p_surround.mp4"
NPLAIN, PER = 30, 40
TORZ_CFG = base64.urlsafe_b64encode(json.dumps({"stores": [{"c": "rd", "t": "not-a-real-token-" + "x" * 40}], "cached": True, "filter": "1080p|720p", "pad": "y" * 900}).encode()).decode().rstrip("=")
DEBRID = {  # path prefix: (name, manifest, delay s, stream maker)
    "/stremio/torz/" + TORZ_CFG: ("StremThru Torz", {"id": "st.torz", "version": "0.9.0", "name": "StremThru Torz", "types": ["movie", "series"], "catalogs": [],
        "resources": [{"name": "stream", "types": ["movie", "series"], "idPrefixes": ["tt"]}], "behaviorHints": {"configurable": True}}, 4,
        lambda i: {"name": "[RD+] StremThru Torz\n%s" % ("1080p" if i % 2 == 0 else "720p"), "description": "Big.Buck.Bunny.%d.mkv\n💾 1.%d GB" % (i, i), "url": FILM,
                   "infoHash": "08ada5a7a6183aae1e09d831df6748d566095a1%d" % i, "fileIdx": 0, "behaviorHints": {"bingeGroup": "torz-rd", "filename": "Big.Buck.Bunny.%d.mkv" % i, "videoSize": 1100000000 + i}}),
    "/stremio/store/rd": ("Store | RD", {"id": "st.store.rd", "version": "0.9.0", "name": "Store | RD", "types": ["movie", "series", "other"], "catalogs": [{"type": "other", "id": "st.store.rd", "name": "Store"}],
        "resources": ["catalog", {"name": "meta", "types": ["other"], "idPrefixes": ["st:store:"]}, {"name": "stream", "types": ["movie", "series", "other"], "idPrefixes": ["tt", "st:store:"]}]}, 3,
        lambda i: {"name": "Store | RD\n4K" if i == 0 else "Store | RD\n1080p", "title": "Big Buck Bunny (%d)" % i, "url": FILM, "behaviorHints": {"bingeGroup": "store-rd", "filename": "bbb.%d.mp4" % i}}),
    "/realdebrid=not-a-real-key|qualityfilter=480p,scr,cam": ("Torrentio RD", {"id": "com.stremio.torrentio.addon", "version": "0.0.14", "name": "Torrentio RD", "types": ["movie", "series", "anime", "other"],
        "catalogs": [], "resources": ["stream"], "idPrefixes": ["tt", "kitsu"], "behaviorHints": {"configurable": True, "configurationRequired": False}}, 5,
        lambda i: {"name": "[RD+] Torrentio\n%s" % ("2160p" if i == 0 else "1080p"), "title": "Big.Buck.Bunny.%d\n👤 %d 💾 2.%d GB ⚙️ ThePirateBay" % (i, 10 + i, i), "url": FILM,
                   "behaviorHints": {"bingeGroup": "torrentio|%d" % i, "filename": "Big.Buck.Bunny.%d.mkv" % i}}),
}
# "showcase" (a third argument): five addons each giving one stream written as real ones are, for the sources page's cards
# (the picture's size, ready or not, Arabic dub and subtitles, the platform, HDR, the sound, a camera recording, few seeds)
SHOW = sys.argv[3] == "showcase" if len(sys.argv) > 3 else False
SHOWCASE = [
  ("Torrentio RD", "/show/torrentio-rd", {"name": "[RD+] Torrentio\n4k DV | HDR", "title": "Inception.2010.2160p.UHD.BluRay.REMUX.DV.HDR.HEVC.TrueHD.Atmos.7.1-FGT\n👤 120 💾 58.2 GB ⚙️ ThePirateBay\nSubs: Arabic, English", "url": FILM}),
  ("Store | RD", "/show/store-rd", {"name": "Store | RD ⚡\n1080p", "title": "Inception.2010.1080p.SHAHID.WEB-DL.Arabic.Dubbed.HEVC.DD5.1.Arabic.Subs\n💾 3.4 GB", "url": FILM}),
  ("StremThru Torz", "/show/torz", {"name": "[RD+] StremThru Torz\n1080p", "title": "Inception.2010.1080p.NF.WEB-DL.DDP5.1.x264\n💾 11.7 GB", "url": FILM}),
  ("Comet RD", "/show/comet", {"name": "[RD download] Comet\n720p", "title": "Inception.2010.720p.AMZN.WEBRip.AAC2.0.x264\n💾 1.1 GB", "url": FILM}),
  ("Torrentio", "/show/torrentio", {"name": "Torrentio\nCAM", "title": "Inception.2010.HDCAM\n👤 3 💾 0.9 GB ⚙️ 1337x", "infoHash": "08ada5a7a6183aae1e09d831df6748d566095a10", "fileIdx": 0}),
]
# "dups" (a third argument): the same file (its name and size) from three addons, one of them giving an address that
# doesn't play (the first ready one: the card plays it first, then the same file from the next addon), and another file
# from a fourth; and "Mock Drama", a series with no IMDb number (its own ids, as some addons' Chinese and Korean series),
# its episodes named only by their numbers ("Season 1 Episode 2"), one season
DUPS = sys.argv[3] == "dups" if len(sys.argv) > 3 else False
SAME_T = "Mock.Show.2023.1080p.WEB-DL.DDP5.1.x264-GRP\n💾 2.5 GB"
DUPSET = [
  ("Same A", "/dup/a", {"name": "[RD+] Same A\n1080p", "title": SAME_T, "url": BASE + "/broken/same-a.mkv"}),
  ("Same B", "/dup/b", {"name": "[RD+] Same B\n1080p", "title": SAME_T, "url": FILM}),
  ("Same C", "/dup/c", {"name": "[RD download] Same C\n1080p", "title": SAME_T, "url": FILM}),
  ("Other D", "/dup/d", {"name": "Other D\n720p", "title": "Mock.Show.2023.720p.WEBRip.x264-OTHER\n💾 1.1 GB", "url": FILM}),
]
DRAMA = {"id": "mockdrama:77", "type": "series", "name": "Mock Drama", "releaseInfo": "2023", "poster": "", "description": "A made-up series for the test.",
         "videos": [{"id": "mockdrama:77:1:%d" % e, "title": "Season 1 Episode %d" % e, "season": 1, "episode": e, "released": "2023-01-0%dT00:00:00.000Z" % e} for e in range(1, 5)]}
DRAMA_MAN = {"id": "mock.drama", "version": "1.0.0", "name": "Mock Drama Addon", "types": ["series"], "catalogs": [], "resources": [{"name": "meta", "types": ["series"], "idPrefixes": ["mockdrama:"]}, {"name": "stream", "types": ["series"], "idPrefixes": ["mockdrama:"]}], "idPrefixes": ["mockdrama:"]}
def plain_man(n): return {"id": "test.plain.%d" % n, "version": "1.0.0", "name": "Plain %d" % n, "resources": ["stream"], "types": ["movie", "series"], "catalogs": [], "idPrefixes": ["tt"]}
def entry(url, m): return {"transportUrl": url, "transportName": "http", "manifest": m, "flags": {}}
addons = [entry("https://v3-cinemeta.strem.io/manifest.json", {"id": "com.linvo.cinemeta", "version": "3.0.0", "name": "Cinemeta", "resources": ["catalog", "meta", "addon_catalog"], "types": ["movie", "series"], "catalogs": []})]
def show_man(name, path): return {"id": "show" + path.replace("/", "."), "version": "1.0.0", "name": name, "resources": ["stream"], "types": ["movie", "series"], "catalogs": [], "idPrefixes": ["tt"]}
if SHOW: addons += [entry(BASE + path + "/manifest.json", show_man(name, path)) for name, path, _ in SHOWCASE]
elif DUPS: addons += [entry(BASE + path + "/manifest.json", show_man(name, path)) for name, path, _ in DUPSET] + [entry(BASE + "/drama/manifest.json", DRAMA_MAN)]
else:
  addons += [entry(BASE + "/plain/%d/manifest.json" % n, plain_man(n)) for n in range(1, NPLAIN + 1)]
  addons += [entry(BASE + p + "/manifest.json", d[1]) for p, d in DEBRID.items()]
with open(LIST, "w") as f: json.dump(addons, f)
print(("stream-mock: dups: %s, and Mock Drama" % ", ".join(x[0] for x in DUPSET)) if DUPS else ("stream-mock: showcase: %s" % ", ".join(x[0] for x in SHOWCASE)) if SHOW else ("stream-mock: %d addons giving streams (%d plain, then %s); the longest address %d characters" % (NPLAIN + len(DEBRID), NPLAIN, ", ".join(d[0] for d in DEBRID.values()), max(len(a["transportUrl"]) for a in addons))), flush=True)

class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def send(self, code, obj):
        b = json.dumps(obj, ensure_ascii=False).encode()
        self.send_response(code); self.send_header("Content-Type", "application/json; charset=utf-8"); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
    def do_GET(self):
        from urllib.parse import unquote
        p = unquote(self.path.split("?")[0])
        for pre, (name, man, delay, mk) in DEBRID.items():
            if p.startswith(pre + "/"):
                rest = p[len(pre):]
                if rest == "/manifest.json": return self.send(200, man)
                if rest.startswith("/stream/"):
                    print("stream-mock: %s asked for %s (its answer in %d s)" % (name, rest, delay), flush=True); time.sleep(delay)
                    return self.send(200, {"streams": [mk(i) for i in range(5)]})
                return self.send(404, {})
        for name, path, st in SHOWCASE:
            if p.startswith(path + "/"):
                if p.endswith("/manifest.json"): return self.send(200, show_man(name, path))
                if "/stream/" in p: print("stream-mock: %s asked (showcase)" % name, flush=True); return self.send(200, {"streams": [st]})
        for name, path, st in DUPSET:
            if DUPS and p.startswith(path + "/"):
                if p.endswith("/manifest.json"): return self.send(200, show_man(name, path))
                if "/stream/" in p: print("stream-mock: %s asked (dups)" % name, flush=True); time.sleep({"Same B": 1.5, "Same C": 3}.get(name, 0)); return self.send(200, {"streams": [st]})   # (Same A answers first: the card's first)
        if p.startswith("/broken/"): print("stream-mock: the address that doesn't play asked (%s)" % p, flush=True); return self.send(404, {})
        if p.startswith("/drama/"):
            if p.endswith("/manifest.json"): return self.send(200, DRAMA_MAN)
            if p.startswith("/drama/meta/"): print("stream-mock: Mock Drama's page asked", flush=True); return self.send(200, {"meta": DRAMA})
            if p.startswith("/drama/stream/"): print("stream-mock: Mock Drama's episode asked (%s)" % p.rsplit("/", 1)[-1], flush=True); return self.send(200, {"streams": [{"name": "Mock Drama\n720p", "title": "Mock Drama episode", "url": FILM}]})
        if p.startswith("/plain/"):
            n = p.split("/")[2]
            if p.endswith("/manifest.json"): return self.send(200, plain_man(int(n)))
            if "/stream/" in p:
                print("stream-mock: Plain %s asked" % n, flush=True)
                return self.send(200, {"streams": [{"name": "Plain %s\n1080p" % n, "title": "Plain %s stream %d" % (n, i), "url": FILM} for i in range(PER)]})
        print("stream-mock: not known: %s" % p[:120], flush=True); self.send(404, {})

ThreadingHTTPServer(("0.0.0.0", PORT), H).serve_forever()
