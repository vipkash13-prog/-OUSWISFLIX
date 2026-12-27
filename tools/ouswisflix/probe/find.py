# TMDB's find answer: "id series original_language year title" (a series first, as the TV takes it)
import json, sys
try: j = json.load(open(sys.argv[1]))
except Exception: print("0 0 - 0 ?"); sys.exit()
tv, mv = j.get("tv_results") or [], j.get("movie_results") or []
r, s = (tv[0], 1) if tv else (mv[0], 0) if mv else ({}, 0)
d = r.get("first_air_date") if s else r.get("release_date")
print(r.get("id", 0), s, r.get("original_language") or "-", (d or "0")[:4], r.get("original_name" if s else "original_title") or r.get("name") or r.get("title") or "?")
