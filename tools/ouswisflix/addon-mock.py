#!/usr/bin/env python3
"""OUSWISFLIX: stand-in addon sites for the emulator's addons test (made-up addons, no content), and the addon list the
app is given as a Stremio account would hold it: more than 40 addons, one with no name in the account's copy (its site
gives its name and catalogs), one whose copy lacks its catalogs, one with no name whose site can't be reached (shown by
its site's name), and one listed twice (shown once).
Usage: addon-mock.py <port> <list-file>"""
import json, sys, time
from http.server import ThreadingHTTPServer, BaseHTTPRequestHandler

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 8090
LIST = sys.argv[2] if len(sys.argv) > 2 else "/tmp/ox-addons.json"
BASE = "http://10.0.2.2:%d" % PORT  # the host, as the emulator reaches it

def cat(i, name): return {"type": "movie", "id": "test-%s" % i, "name": name}
def man(i, name, cats=None):
    m = {"id": "test.addon.%s" % i, "version": "1.0.0", "resources": ["stream"], "types": ["movie"], "catalogs": cats or [], "idPrefixes": ["tt"]}
    if name: m["name"] = name
    return m
SITE = {"noname": man("noname", "Named From Site", [cat("named1", "Named One"), cat("named2", "Named Two")]),
        "nocat": man("nocat", "Test No Catalogs", [cat("nocat1", "No Catalogs One")])}

def entry(url, m): return {"transportUrl": url, "transportName": "http", "manifest": m, "flags": {}}
nocat = man("nocat", "Test No Catalogs"); del nocat["catalogs"]; del nocat["resources"]
addons = [entry("https://v3-cinemeta.strem.io/manifest.json", {"id": "com.linvo.cinemeta", "version": "3.0.0", "name": "Cinemeta", "resources": ["catalog", "meta", "addon_catalog"], "types": ["movie", "series"], "catalogs": []}),
          entry(BASE + "/noname/manifest.json", {"id": "test.addon.noname", "version": "1.0.0"}),  # no name, no catalogs in the account's copy
          entry(BASE + "/nocat/manifest.json", nocat),
          entry("https://noname-down.invalid/manifest.json", {})]  # no name, its site never answers
# OUSWISFLIX: addons named in Arabic, their catalogs too (an Arabic id, a required Arabic choice, a name longer than a
# row's title holds), the same addon installed twice with two settings, one catalog empty; before them an addon whose
# 8 catalogs answer only after 30 s (it must not hold back the rows after it)
SLOW = {"id": "test.addon.slow", "version": "1.0.0", "name": "Slow Catalogs", "resources": ["catalog"], "types": ["movie"], "idPrefixes": ["tt"],
        "catalogs": [{"type": "movie", "id": "slow-%d" % j, "name": "Slow Row %d" % j} for j in range(1, 9)]}
LONGAR = "قائمة عربية طويلة جداً تتجاوز طول عنوان الصف المعتاد في الصفحة الرئيسية للتجربة"
def arab(cfg): return {"id": "test.addon.baqala", "version": "1.0.0", "name": "بقالة جيهيو التجريبية", "resources": ["catalog"], "types": ["movie", "series"], "idPrefixes": ["tt"],
    "catalogs": [{"type": "series", "id": "yadisk-default", "name": "مسلسلات كورية"}, {"type": "movie", "id": "أفلام-عربية", "name": "أفلام عربية"},
                 {"type": "movie", "id": "genre-req", "name": "حسب النوع", "extra": [{"name": "genre", "isRequired": True, "options": ["دراما", "كوميديا"]}]},
                 {"type": "series", "id": "long-ar", "name": LONGAR}, {"type": "movie", "id": "empty-ar", "name": "قائمة فاضية"}]}
addons += [entry(BASE + "/slow/manifest.json", SLOW), entry(BASE + "/baqala/one/manifest.json", arab("one")), entry(BASE + "/baqala/two/manifest.json", arab("two"))]
addons += [entry(BASE + "/good/%d/manifest.json" % n, man(n, "Filler %d" % n)) for n in range(1, 45)]
addons.append(entry(BASE + "/good/1/manifest.json", man(1, "Filler 1")))  # the same addon twice
addons.append(entry(BASE + "/good/last/manifest.json", man("last", "Last Addon")))
# five addons with 45 catalogs each (225: Home's rows stopped at 128 in all)
import os
BIGN, BIGC = int(os.environ.get("MOCK_BIG", "5")), 45   # (OUSWISFLIX: MOCK_BIG=13: more catalogs than Home holds, emu-test.sh roomwalk)
def big(k): return {"id": "test.addon.big%d" % k, "version": "1.0.0", "name": "Big Catalogs %d" % k, "resources": ["catalog"], "types": ["movie", "series"], "idPrefixes": ["tt"],
                    "catalogs": [{"type": "movie" if j % 2 == 0 else "series", "id": "big%d-%d" % (k, j), "name": "Big %d Row %d" % (k, j)} for j in range(1, BIGC + 1)]}
addons += [entry(BASE + "/big/%d/manifest.json" % k, big(k)) for k in range(1, BIGN + 1)]
if os.environ.get("MOCK_LATE"):  # a small addon after them all, as one just installed comes last
    addons.append(entry(BASE + "/late/manifest.json", {"id": "test.addon.late", "version": "1.0.0", "name": "Late Small", "resources": ["catalog"], "types": ["movie"], "idPrefixes": ["tt"],
                  "catalogs": [{"type": "movie", "id": "late-%d" % j, "name": "Late Row %d" % j} for j in range(1, 7)]}))
with open(LIST, "w") as f: json.dump(addons, f)
print("mock: %d addons in the list, %d different" % (len(addons), len({a["transportUrl"] for a in addons})), flush=True)
seen = set(); ncat = 0
for a in addons:
    if a["transportUrl"] in seen: continue
    seen.add(a["transportUrl"]); k = a["transportUrl"].split("/")[-2] if a["transportUrl"].startswith(BASE) else ""
    ncat += len((SITE[k] if k in SITE else a["manifest"]).get("catalogs", []))
print("mock: %d catalogs on the addons (as the app has them once filled)" % ncat, flush=True)
print("mock: the last catalog: big%d-%d" % (BIGN, BIGC), flush=True)
FILMS = [("tt0111161", "movie", "Test Film One"), ("tt0068646", "movie", "Test Film Two"), ("tt0903747", "series", "Test Series One")]

SLOWN = 0
class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def send(self, code, body):
        b = body.encode()
        self.send_response(code); self.send_header("Content-Type", "application/json"); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)
    def do_GET(self):
        p = self.path.split("?")[0]; print("mock: GET %s" % p, flush=True)
        for k, m in SITE.items():
            if p == "/%s/manifest.json" % k: return self.send(200, json.dumps(m))
        if p.startswith("/good/") and p.endswith("/manifest.json"):
            i = p[6:-14]; return self.send(200, json.dumps(man(i, "Last Addon" if i == "last" else "Filler %s" % i)))
        global SLOWN
        if p.startswith("/slow/") and "/catalog/" in p:
            SLOWN += 1
            try: time.sleep(30)
            finally: SLOWN -= 1
        if p.startswith("/baqala/") and "/catalog/" in p and SLOWN > 0: print("mock: an Arabic addon's catalog asked while the slow ones still wait (%d)" % SLOWN, flush=True)
        if "/catalog/" in p and "empty-ar" in p: return self.send(200, json.dumps({"metas": []}))
        if "/catalog/" in p: return self.send(200, json.dumps({"metas": [{"id": i, "type": t, "name": n} for i, t, n in FILMS]}))
        self.send(404, "{}")

ThreadingHTTPServer(("0.0.0.0", PORT), H).serve_forever()
