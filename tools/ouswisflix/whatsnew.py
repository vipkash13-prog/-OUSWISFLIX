#!/usr/bin/env python3
"""OUSWISFLIX: «ما الجديد» (Settings › About, Up from its first row) shows assets/whatsnew.json. This writes that file
from the version being built and its own Arabic notes (release-notes/<version>.md, the same lines the in-app update
shows; "a name: what it does" lines as the page's bold name and the words under it), so the page always carries this version's number and news, never the source project's old 1.2 page.
The version: $SB_VERSION if set (a test build), else pkg/appinfo.json. No notes file for it: the newest one not above
it. The file's "support" part (the project's GitHub code) is kept as it is. Usage: whatsnew.py [repo root]"""
import json, os, re, sys

root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
key = lambda v: tuple(int(x) for x in v.split("."))
ver = os.environ.get("SB_VERSION", "").strip() or json.load(open(os.path.join(root, "pkg", "appinfo.json")))["version"]
if not re.fullmatch(r"\d+\.\d+\.\d+", ver): sys.exit("whatsnew: not a version: %r" % ver)
notes = os.path.join(root, "release-notes")
have = sorted((f[:-3] for f in os.listdir(notes) if re.fullmatch(r"\d+\.\d+\.\d+\.md", f)), key=key)
pick = [v for v in have if key(v) <= key(ver)]
if not pick: print("whatsnew: no notes up to %s: the file is left as it is" % ver); sys.exit(0)
src = pick[-1]
items = [ln[2:].strip() for ln in open(os.path.join(notes, src + ".md"), encoding="utf-8") if ln.startswith("- ") and ln[2:].strip()]
if not items: print("whatsnew: %s.md has no lines: the file is left as it is" % src); sys.exit(0)
path = os.path.join(root, "assets", "whatsnew.json")
old = json.load(open(path, encoding="utf-8")) if os.path.isfile(path) else {}
def cut(t, n):  # at most n bytes in UTF-8 (the app's own room for it), at a space: never half a letter
    if len(t.encode()) <= n: return t, ""
    b = t.encode()[:n].decode("utf-8", "ignore"); i = b.rfind(" "); i = i if i > 0 else len(b)
    return t[:i].rstrip(), t[i:].strip()
def item(line):  # "a name: what it does" -> its name in bold, the rest under it (the page's own way); else split at
    # its first Arabic comma, else at a space; a short line stays whole in bold (the bold name: two lines at most)
    if len(line.encode()) <= 90: return {"icon": "g_spark", "title": line}
    for s in (":", "\u060c"):
        h, sep, r = line.partition(s)
        if sep and r.strip() and len(h.encode()) <= 90: break
    else: h, r = cut(line, 90)
    o = {"icon": "g_spark", "title": h.strip()}
    if r.strip(): o["text"] = cut(r.strip(), 290)[0]
    return o
out = {"version": ver, "items": [item(t) for t in items[:6]]}
if "support" in old: out["support"] = old["support"]
text = json.dumps(out, ensure_ascii=False, indent=2) + "\n"
if not os.path.isfile(path) or open(path, encoding="utf-8").read() != text: open(path, "w", encoding="utf-8").write(text)
print("whatsnew: version %s, %d lines from release-notes/%s.md" % (ver, len(out["items"]), src))
