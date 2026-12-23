#!/usr/bin/env bash
# فحص قاعدة بيانات الأفلام: هل المفتاح موجود، وهل للأعمال اسم ووصف وشعار بالعربي. لا يطبع المفتاح أبداً.
set -u
# مفتاح «جيميناي» للترجمة: موجود؟ مقبول؟ وترجمة جملة قصيرة. لا يُطبع المفتاح أبداً.
if [ -n "${GEMINI_API_KEY:-}" ]; then
  echo "مفتاح جيميناي: موجود (طوله ${#GEMINI_API_KEY} حرف، لا يُطبع)"
  st=$(curl -s -m 20 -o /dev/null -w '%{http_code}' -H "x-goog-api-key: $GEMINI_API_KEY" "https://generativelanguage.googleapis.com/v1beta/models?pageSize=1")
  echo "• جيميناي يقبل المفتاح: $([ "$st" = 200 ] && echo نعم || echo "لا (الرد $st)")"
  for m in gemini-2.5-flash-lite gemini-2.0-flash gemini-flash-latest gemini-2.5-flash; do
    st=$(curl -s -m 40 -o /tmp/gm.json -w '%{http_code}' -H "x-goog-api-key: $GEMINI_API_KEY" -H 'Content-Type: application/json' \
      -d '{"contents":[{"parts":[{"text":"Translate into natural Modern Standard Arabic, reply with the translation only:\n\nA retired detective returns for one last case."}]}],"generationConfig":{"temperature":0.2}}' \
      "https://generativelanguage.googleapis.com/v1beta/models/$m:generateContent")
    echo "• ترجمة تجريبية بالنموذج $m: الرد $st — $(python3 -c 'import json
try: d=json.load(open("/tmp/gm.json")); print(d["candidates"][0]["content"]["parts"][0]["text"].strip()[:120])
except Exception: print("")')"
    [ "$st" = 200 ] && break
  done; rm -f /tmp/gm.json
else echo "مفتاح جيميناي: غير موجود في هذا البناء"; fi
# مفتاح «فان آرت»: موجود؟ مقبول؟ وكم شعار عربي لأعمال معروفة. لا يُطبع المفتاح أبداً.
if [ -n "${FANART_API_KEY:-}" ]; then
  echo "مفتاح فان آرت: موجود (طوله ${#FANART_API_KEY} حرف، لا يُطبع)"
  fa() { curl -s -m 20 -o /tmp/fa.json -w '%{http_code}' "https://webservice.fanart.tv/v3/$1?api_key=$FANART_API_KEY"; }
  st=$(fa movies/603); echo "• فان آرت يقبل المفتاح: $([ "$st" = 200 ] && echo نعم || echo "لا (الرد $st)")"
  for t in "movies/603 ماتركس" "movies/19995 أفاتار" "tv/81189 بريكنج_باد" "tv/121361 لعبة_العروش"; do set -- $t; st=$(fa "$1")
    python3 -c 'import sys,json
st,name=sys.argv[1],sys.argv[2]
try: d=json.load(open("/tmp/fa.json"))
except Exception: d={}
lg=[x for k in ("hdmovielogo","movielogo","hdtvlogo","clearlogo") for x in d.get(k,[])]
bg=d.get("moviebackground",[])+d.get("showbackground",[])
print("• %s: الرد %s، شعارات %d منها عربي %d، خلفيات %d" % (name.replace("_"," "), st, len(lg), sum(1 for x in lg if x.get("lang")=="ar"), len(bg)))' "$st" "$2"; done
  rm -f /tmp/fa.json
else echo "مفتاح فان آرت: غير موجود في هذا البناء"; fi
if [ -z "${TMDB_API_KEY:-}" ]; then echo "المفتاح: غير موجود في هذا البناء"; exit 0; fi
echo "المفتاح: موجود (طوله ${#TMDB_API_KEY} حرف، لا يُطبع)"
API=https://api.themoviedb.org/3
get() { # $1 = المسار
  if [ ${#TMDB_API_KEY} -gt 40 ]; then curl -s -m 20 -H "Authorization: Bearer $TMDB_API_KEY" "$API$1"
  else case "$1" in *\?*) s='&';; *) s='?';; esac; curl -s -m 20 "$API$1${s}api_key=$TMDB_API_KEY"; fi; }
check() { # $1 نوع (tv|movie)، $2 اسم البحث، $3 السنة
  local q; q=$(python3 -c 'import sys,urllib.parse;print(urllib.parse.quote(sys.argv[1]))' "$2")
  local yk=year; [ "$1" = tv ] && yk=first_air_date_year
  local id; id=$(get "/search/$1?query=$q&$yk=$3" | python3 -c 'import sys,json
try: r=json.load(sys.stdin).get("results") or []
except Exception: r=[]
print(r[0]["id"] if r else "")')
  [ -z "$id" ] && id=$(get "/search/$1?query=$q" | python3 -c 'import sys,json
try: r=json.load(sys.stdin).get("results") or []
except Exception: r=[]
print(r[0]["id"] if r else "")')
  if [ -z "$id" ]; then echo "• $2 ($3): غير موجود في قاعدة البيانات"; return; fi
  get "/$1/$id?language=ar&append_to_response=images,translations&include_image_language=ar" | python3 -c '
import sys,json
name=sys.argv[1]; d=json.load(sys.stdin)
tr=[t for t in d.get("translations",{}).get("translations",[]) if t.get("iso_639_1")=="ar"]
td=tr[0]["data"] if tr else {}
ttl=td.get("title") or td.get("name") or ""
ov=td.get("overview") or ""
lg=d.get("images",{}).get("logos",[])
yn=lambda b: "فيه عربي" if b else "ما فيه"
print("• %s (رقمه %s): الاسم: %s، الوصف: %s، الشعار: %s" % (name, d.get("id"), yn(ttl), yn(ov), yn(lg)))
' "$2"
}
check tv "The Best Match" 2026
check movie "Proxies" 2025
check movie "In a Holidaze" 2025
check movie "Nobody" 2021
check tv "Castlevania" 2017
# البوستر العربي للعمل رقم ١ (الباهت): مقاسات البوسترات العربية وتصويتها، لمعرفة سبب البهتان
posters() { # $1 اسم البحث
  local q; q=$(python3 -c 'import sys,urllib.parse;print(urllib.parse.quote(sys.argv[1]))' "$1")
  local r; r=$(get "/search/multi?query=$q" | python3 -c 'import sys,json
try: r=[x for x in (json.load(sys.stdin).get("results") or []) if x.get("media_type") in ("tv","movie")]
except Exception: r=[]
print("%s %s" % (r[0]["media_type"], r[0]["id"]) if r else "")')
  if [ -z "$r" ]; then echo "• بوسترات $1: غير موجود"; return; fi
  set -- "$1" $r
  get "/$2/$3/images?include_image_language=ar,null,en" | python3 -c '
import sys,json
d=json.load(sys.stdin); ps=d.get("posters",[])
for lang in ("ar","en",None):
  l=[p for p in ps if p.get("iso_639_1")==lang]
  print("• بوسترات %s (%s %s) لغة %s: %d — %s" % (sys.argv[1], sys.argv[2], sys.argv[3], lang or "بلا نص", len(l), "، ".join("عرض %s تصويت %s/%s" % (p.get("width"), p.get("vote_average"), p.get("vote_count")) for p in l[:6])))
' "$1" "$2" "$3"
}
posters "You Can See Everything"
# OUSWISFLIX: the built-in subtitle sources (SubDL, Subsource): whether the key answers, and the answer's shape (field
# names and counts only; the keys never printed)
shape() { python3 -c '
import json,sys
try: d=json.load(open(sys.argv[1]))
except Exception as e: print("   not JSON"); sys.exit()
def keys(o): return ",".join(sorted(o.keys())) if isinstance(o,dict) else type(o).__name__
print("   top:", keys(d))
for k in ("subtitles","data","results"):
  v=d.get(k) if isinstance(d,dict) else None
  if isinstance(v,list): print("   %s: %d, first: %s" % (k,len(v),keys(v[0]) if v else "-"));
  if isinstance(v,list) and v and isinstance(v[0],dict):
    f=v[0]; print("   sample:", {x:(f[x] if not isinstance(f[x],(dict,list)) else type(f[x]).__name__) for x in list(f)[:14] if x not in ("api_key",)})
' "$1"; }
if [ -n "${SUBDL_API_KEY:-}" ]; then
  echo "مفتاح SubDL: موجود (طوله ${#SUBDL_API_KEY} حرف، لا يُطبع)"
  st=$(curl -s -m 25 -o /tmp/sd.json -w '%{http_code}' "https://api.subdl.com/api/v1/subtitles?api_key=$SUBDL_API_KEY&imdb_id=tt0133093&type=movie&languages=AR,EN&subs_per_page=5"); echo "SubDL (فيلم): HTTP $st"; shape /tmp/sd.json
  st=$(curl -s -m 25 -o /tmp/sd2.json -w '%{http_code}' "https://api.subdl.com/api/v1/subtitles?api_key=$SUBDL_API_KEY&imdb_id=tt0903747&type=tv&season_number=1&episode_number=2&languages=AR&subs_per_page=5"); echo "SubDL (حلقة): HTTP $st"; shape /tmp/sd2.json
  u=$(python3 -c 'import json;d=json.load(open("/tmp/sd.json"));print(d["subtitles"][0]["url"])' 2>/dev/null); [ -n "$u" ] && { st=$(curl -s -m 25 -o /tmp/sd.zip -w '%{http_code}' "https://dl.subdl.com$u"); echo "SubDL تنزيل: HTTP $st, $(head -c 2 /tmp/sd.zip | od -An -c | tr -d ' ')"; }
  rm -f /tmp/sd.json /tmp/sd2.json /tmp/sd.zip
else echo "مفتاح SubDL: غير موجود"; fi
if [ -n "${SUBSOURCE_API_KEY:-}" ]; then
  echo "مفتاح Subsource: موجود (طوله ${#SUBSOURCE_API_KEY} حرف، لا يُطبع)"
  H="X-API-Key: $SUBSOURCE_API_KEY"
  st=$(curl -s -m 25 -o /tmp/ss.json -w '%{http_code}' -H "$H" "https://api.subsource.net/api/v1/movies/search?searchType=imdb&imdb=tt0133093"); echo "Subsource بحث (فيلم): HTTP $st"; shape /tmp/ss.json
  mid=$(python3 -c 'import json;d=json.load(open("/tmp/ss.json"));print(d["data"][0]["movieId"])' 2>/dev/null)
  if [ -n "$mid" ]; then st=$(curl -s -m 25 -o /tmp/ss2.json -w '%{http_code}' -H "$H" "https://api.subsource.net/api/v1/subtitles?movieId=$mid&language=arabic&limit=5"); echo "Subsource ترجمات: HTTP $st"; shape /tmp/ss2.json
    sid=$(python3 -c 'import json;d=json.load(open("/tmp/ss2.json"));print(d["data"][0]["subtitleId"])' 2>/dev/null); [ -n "$sid" ] && { st=$(curl -s -m 25 -o /tmp/ss.zip -w '%{http_code}' -H "$H" "https://api.subsource.net/api/v1/subtitles/$sid/download"); echo "Subsource تنزيل: HTTP $st, $(head -c 2 /tmp/ss.zip | od -An -c | tr -d ' ')"; }; fi
  st=$(curl -s -m 25 -o /tmp/ss3.json -w '%{http_code}' -H "$H" "https://api.subsource.net/api/v1/movies/search?searchType=imdb&imdb=tt0903747&season=1"); echo "Subsource بحث (مسلسل، موسم ١): HTTP $st"; shape /tmp/ss3.json
  mid=$(python3 -c 'import json;d=json.load(open("/tmp/ss3.json"));print(d["data"][0]["movieId"])' 2>/dev/null)
  [ -n "$mid" ] && { st=$(curl -s -m 25 -o /tmp/ss4.json -w '%{http_code}' -H "$H" "https://api.subsource.net/api/v1/subtitles?movieId=$mid&language=arabic&limit=5"); echo "Subsource ترجمات مسلسل: HTTP $st"; shape /tmp/ss4.json; }
  rm -f /tmp/ss.json /tmp/ss2.json /tmp/ss3.json /tmp/ss4.json /tmp/ss.zip
else echo "مفتاح Subsource: غير موجود"; fi
true
