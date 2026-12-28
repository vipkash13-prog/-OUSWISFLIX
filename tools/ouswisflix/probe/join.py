# OUSWISFLIX: two answers for the Story World's bonds joined as the app joins them (core/storyw.c): every bond of the
# first, then the second's ones for pairs the first hasn't (each pair once, either way round); the first appearances
# from the first, the second's where the first has none. Written as one answer the app's reader (probe wcheck) reads
import json, sys
def body(p):
    try: j = json.load(open(p))
    except Exception: return None
    t = "".join(x.get("text", "") for x in (((j.get("candidates") or [{}])[0].get("content") or {}).get("parts") or []))
    a, e = t.find("{"), t.rfind("}")
    try: return json.loads(t[a:e + 1]) if a >= 0 and e > a else None
    except Exception: return None
a, b = body(sys.argv[1]), body(sys.argv[2])
if a is None: a, b = b, None
if a is None: sys.exit(1)
links, seen = [], set()
for src in (a, b or {}):
    for l in src.get("links") or []:
        k = tuple(sorted((l.get("a"), l.get("b")), key=str))
        if k in seen: continue
        seen.add(k); links.append(l)
first = {f.get("i"): f for f in (b or {}).get("first") or []}
for f in a.get("first") or []:
    if f.get("season"): first[f.get("i")] = f
out = {"first": list(first.values()), "links": links}
json.dump({"candidates": [{"content": {"parts": [{"text": json.dumps(out, ensure_ascii=False)}]}}]}, open(sys.argv[3], "w"), ensure_ascii=False)
print(len(links))
