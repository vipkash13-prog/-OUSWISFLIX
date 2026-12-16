#!/usr/bin/env bash
# فحص قاعدة بيانات الأفلام: هل المفتاح موجود، وهل للأعمال اسم ووصف وشعار بالعربي. لا يطبع المفتاح أبداً.
set -u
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
