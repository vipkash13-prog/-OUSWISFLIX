#!/usr/bin/env python3
"""OUSWISFLIX: the Arabic store (.github/workflows/ar-data.yml, once a day, on its own: never in the app's build).

From TMDB (the repository's TMDB_API_KEY secret) and Fanart.tv (FANART_API_KEY, for the logo or backdrop TMDB lacks),
in Arabic: the name, the story, the genres, the year, the rating, the IMDb id, the poster, the logo and the backdrop;
for a series also its seasons' names and each episode's name and story. For the most watched films, series and anime,
what is trending, the best rated, Arabic works, Turkish and Korean series (and Korean films).

Written in the form the app's TMDB lookup keeps on the device (core/tmdb.c), one small file a work, so the TV fetches
only the one it needs:
  ar/<last two digits>/<imdb id>.json        the work (a series': no episodes, as a row asks it)
  ar/<last two digits>/<imdb id>.eps.json    a series' episodes {"s:e": [name, story]} and seasons {"s": name}
  ar/<last two digits>/<tv|movie>-<tmdb id>.json  a work by TMDB's id (as Arabic catalogs give): {"see": "<imdb id>"},
                                                  or the work itself when it has no IMDb id
  index.json                                 when, how many works, how many files, the size
  people.json                                the people's Arabic names asked before (kept for the next day)
No key is ever printed: every address with one stays inside this script, and an error says the path alone.
Usage: build_store.py <out-dir> [<previous store dir, for people.json>]"""
import concurrent.futures as cf, datetime, json, os, re, sys, threading, time, urllib.error, urllib.parse, urllib.request

TMDB = os.environ.get('TMDB_API_KEY', '').strip().strip('"\'')
FANART = os.environ.get('FANART_API_KEY', '').strip().strip('"\'')
API = 'https://api.themoviedb.org/3'; IMG = 'https://image.tmdb.org/t/p/w500'; FAPI = 'https://webservice.fanart.tv/v3'
LANG = 'ar'
if len(TMDB) < 20: sys.exit('error: no TMDB key (the TMDB_API_KEY secret)')
OUT = sys.argv[1]; PREV = sys.argv[2] if len(sys.argv) > 2 else ''
_calls = {'tmdb': 0, 'fanart': 0, 'retries': 0}; _lock = threading.Lock()

def get(path, fan=False, tries=5):
    """one call; the key never leaves this function (an error names the path alone)"""
    if fan: url = '%s%s%sapi_key=%s' % (FAPI, path, '&' if '?' in path else '?', FANART); hdr = {}
    elif len(TMDB) > 40: url = API + path; hdr = {'Authorization': 'Bearer ' + TMDB}
    else: url = '%s%s%sapi_key=%s' % (API, path, '&' if '?' in path else '?', urllib.parse.quote(TMDB)); hdr = {}
    hdr['Accept'] = 'application/json'; hdr['User-Agent'] = 'OUSWISFLIX-ar-data'
    for t in range(tries):
        with _lock: _calls['fanart' if fan else 'tmdb'] += 1
        try:
            with urllib.request.urlopen(urllib.request.Request(url, headers=hdr), timeout=30) as r: return json.loads(r.read().decode('utf-8'))
        except urllib.error.HTTPError as e:
            if e.code == 404: return None
            if e.code == 401: sys.exit('error: %s refused the key (%s)' % ('Fanart.tv' if fan else 'TMDB', path.split('?')[0]))
            if e.code in (429, 500, 502, 503, 504): wait = float(e.headers.get('Retry-After') or 0) or (1.5 * (t + 1))
            else: return None
        except Exception: wait = 1.5 * (t + 1)
        with _lock: _calls['retries'] += 1
        time.sleep(min(wait, 20))
    return None

# ---- which works ----
LISTS = [  # (kind, path, pages)
    ('movie', '/movie/popular?language=ar', 40), ('tv', '/tv/popular?language=ar', 40),
    ('movie', '/trending/movie/week?language=ar', 10), ('tv', '/trending/tv/week?language=ar', 10),
    ('movie', '/trending/movie/day?language=ar', 3), ('tv', '/trending/tv/day?language=ar', 3),
    ('movie', '/movie/top_rated?language=ar', 25), ('tv', '/tv/top_rated?language=ar', 25),
    ('tv', '/discover/tv?language=ar&with_genres=16&with_original_language=ja&sort_by=popularity.desc', 25),   # anime
    ('movie', '/discover/movie?language=ar&with_genres=16&with_original_language=ja&sort_by=popularity.desc', 10),
    ('movie', '/discover/movie?language=ar&with_original_language=ar&sort_by=popularity.desc', 20),           # Arabic
    ('tv', '/discover/tv?language=ar&with_original_language=ar&sort_by=popularity.desc', 20),
    ('tv', '/discover/tv?language=ar&with_original_language=tr&sort_by=popularity.desc', 20),                # Turkish
    ('tv', '/discover/tv?language=ar&with_original_language=ko&sort_by=popularity.desc', 20),                # Korean
    ('movie', '/discover/movie?language=ar&with_original_language=ko&sort_by=popularity.desc', 8),
]
def works():
    seen = {}; jobs = [(k, p, n) for k, p, ps in LISTS for n in range(1, ps + 1)]
    def one(a):
        k, p, n = a; d = get('%s&page=%d' % (p, n)); return [(k, int(r['id'])) for r in (d or {}).get('results', []) if r.get('id')]
    with cf.ThreadPoolExecutor(12) as ex:
        for got in ex.map(one, jobs):
            for w in got: seen.setdefault(w, len(seen))
    return list(seen)

# ---- one work, as core/tmdb.c's fetch() makes it ----
def best_image(lst, lang):
    b = None
    for x in lst or []:
        fp = x.get('file_path') or ''; il = x.get('iso_639_1') or ''
        if il != lang or fp.lower().endswith('.svg'): continue
        ar = x.get('aspect_ratio') or 0
        if 0 < ar < 1 and ((x.get('width') or 2000) < 1000 or (x.get('vote_count') or 0) < 1): continue
        va = x.get('vote_average') or 0; vb = (b.get('vote_average') or 0) if b else 0
        if not b or va > vb or (va == vb and (x.get('vote_count') or 0) > (b.get('vote_count') or 0)): b = x
    return b.get('file_path') if b else ''
def fan_pick(lst, lang):
    b = None
    for x in lst or []:
        if lang and (x.get('lang') or '') != lang: continue
        u = x.get('url') or ''
        if not u.startswith(('https://', 'http://')): continue
        if not b or int(x.get('likes') or 0) > int(b.get('likes') or 0): b = x
    return b.get('url') if b else ''
def fanart(kind, fid):
    if len(FANART) < 16 or not fid: return '', ''
    j = get('/%s/%s' % ('tv' if kind == 'tv' else 'movies', fid), fan=True, tries=3) or {}
    tv = kind == 'tv'; lg = fan_pick(j.get('hdtvlogo' if tv else 'hdmovielogo'), LANG) or fan_pick(j.get('clearlogo' if tv else 'movielogo'), LANG)
    bl = j.get('showbackground' if tv else 'moviebackground'); bg = fan_pick(bl, '00') or fan_pick(bl, '') or fan_pick(bl, LANG)
    return lg, bg
PEOPLE = {}; _plock = threading.Lock()
def person_ar(pid):
    k = str(pid)
    with _plock:
        if k in PEOPLE: return PEOPLE[k]
    pr = get('/person/%d' % pid) or {}; nm = ''
    for a in pr.get('also_known_as') or []:
        if isinstance(a, str) and re.search('[\u0600-\u06ff]', a): nm = a; break
    with _plock: PEOPLE[k] = nm
    return nm
def build(kind, tid):
    d = get('/%s/%d?language=ar&append_to_response=images,translations,credits,external_ids&include_image_language=ar,null' % (kind, tid))
    if not d or not d.get('id'): return None
    name = ov = ''
    for pas in (0, 1):
        for t in (d.get('translations') or {}).get('translations') or []:
            td = t.get('data') or {}
            if t.get('iso_639_1') != 'ar' or (pas == 0 and t.get('iso_3166_1') != 'AR'): continue
            if not name: name = td.get('title') or td.get('name') or ''
            if not ov: ov = td.get('overview') or ''
    im = d.get('images') or {}; lg = best_image(im.get('logos'), LANG); po = best_image(im.get('posters'), LANG)
    v = {'name': name, 'overview': ov, 'genres': [g['name'] for g in d.get('genres') or [] if g.get('name')],
         'logo': IMG + lg if lg else '', 'poster': IMG + po if po else '', 'pv': 5}
    bd = best_image(im.get('backdrops'), '') or best_image(im.get('backdrops'), LANG); bg = 'https://image.tmdb.org/t/p/w1280' + bd if bd else ''
    if (not lg or not bg) and len(FANART) >= 16:
        fid = str((d.get('external_ids') or {}).get('tvdb_id') or '') if kind == 'tv' else str(tid)
        if fid and fid != '0':
            flg, fbg = fanart(kind, fid)
            if not lg and flg: v['logo'] = flg; v['flogo'] = 1
            if not bg and fbg: bg = fbg
    v['bg'] = bg
    if len(FANART) >= 16: v['fa'] = 1
    nfx = any('Netflix' in (x.get('name') or '') or 'NETFLIX' in (x.get('name') or '') for q in ('networks', 'production_companies') for x in d.get(q) or [])
    if nfx: v['nfx'] = 1
    if (not po and v['logo']) or nfx:
        tp = best_image(im.get('posters'), '')
        if tp: v['tpo'] = IMG + tp
    if kind == 'tv':
        today = datetime.date.today(); le = d.get('last_episode_to_air') or {}; ne = d.get('next_episode_to_air') or {}
        try:
            ago = (today - datetime.date.fromisoformat(le.get('air_date') or '')).days
            if 0 <= ago < 8: v['nep'] = 1
        except ValueError: pass
        if ne.get('episode_number') == 1 and (ne.get('season_number') or 0) > 1: v['nss'] = 1
    nm = {}; cr = d.get('credits') or {}
    for c in (cr.get('cast') or [])[:6] + [c for c in cr.get('crew') or [] if c.get('job') in ('Director', 'Writer', 'Screenplay')][:3]:
        en = c.get('name') or ''
        if c.get('id') and en and en not in nm:
            a = person_ar(int(c['id']))
            if a: nm[en] = a
    v['names'] = nm; v['eps'] = {}
    imdb = d.get('imdb_id') if kind == 'movie' else (d.get('external_ids') or {}).get('imdb_id')
    date = d.get('release_date') if kind == 'movie' else d.get('first_air_date')
    v['year'] = (date or '')[:4]; v['rating'] = round(float(d.get('vote_average') or 0), 1); v['imdb'] = imdb or ''; v['tmdb'] = '%s-%d' % (kind, tid)
    eps = sn = None
    if kind == 'tv':
        v['lt'] = 1; eps = {}; sn = {}
        for s in d.get('seasons') or []:
            if not s.get('episode_count'): continue
            no = int(s.get('season_number') or 0); sd = get('/tv/%d/season/%d?language=ar' % (tid, no)) or {}
            if s.get('name'): sn[str(no)] = s.get('name')
            for e in sd.get('episodes') or []:
                en, eo = e.get('name') or '', e.get('overview') or ''
                if en or eo: eps['%d:%d' % (no, int(e.get('episode_number') or 0))] = [en, eo]
    return v, eps, sn, imdb

def shard(key): digits = re.sub(r'\D', '', key); return (digits[-2:] if len(digits) >= 2 else '00').rjust(2, '0')
def write(rel, obj):
    p = os.path.join(OUT, rel); os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p, 'w', encoding='utf-8') as f: json.dump(obj, f, ensure_ascii=False, separators=(',', ':'))

def main():
    t0 = time.time()
    if PREV and os.path.exists(os.path.join(PREV, 'people.json')):
        try: PEOPLE.update(json.load(open(os.path.join(PREV, 'people.json'), encoding='utf-8')))
        except Exception: pass
    print('== the people\'s Arabic names kept from before: %d' % len(PEOPLE), flush=True)
    W = works(); print('== works in the lists: %d (films %d, series %d)' % (len(W), sum(1 for k, _ in W if k == 'movie'), sum(1 for k, _ in W if k == 'tv')), flush=True)
    n = {'works': 0, 'with_ar_overview': 0, 'with_ar_logo': 0, 'series_eps': 0, 'no_imdb': 0, 'failed': 0}
    def one(w):
        try: return w, build(*w)
        except SystemExit: raise
        except Exception as e: return w, ('error', type(e).__name__)
    done = 0
    with cf.ThreadPoolExecutor(10) as ex:
        for (kind, tid), r in ex.map(one, W):
            done += 1
            if done % 500 == 0: print('   %d of %d' % (done, len(W)), flush=True)
            if not r or r[0] == 'error': n['failed'] += 1; continue
            v, eps, sn, imdb = r; tk = '%s-%d' % (kind, tid)
            if imdb and re.fullmatch(r'tt\d{5,10}', imdb):
                write('ar/%s/%s.json' % (shard(imdb), imdb), v); write('ar/%s/%s.json' % (shard(tk), tk), {'see': imdb}); key = imdb
            else: write('ar/%s/%s.json' % (shard(tk), tk), v); key = tk; n['no_imdb'] += 1
            if eps is not None: write('ar/%s/%s.eps.json' % (shard(key), key), {'eps': eps, 'seasons': sn}); n['series_eps'] += 1
            n['works'] += 1; n['with_ar_overview'] += bool(v['overview']); n['with_ar_logo'] += bool(v['logo'])
    write('people.json', PEOPLE)
    files = size = 0
    for root, _, fs in os.walk(OUT):
        for f in fs: files += 1; size += os.path.getsize(os.path.join(root, f))
    idx = dict(n, when=datetime.datetime.utcnow().strftime('%Y-%m-%dT%H:%MZ'), files=files, bytes=size, lang=LANG,
               calls=dict(_calls), minutes=round((time.time() - t0) / 60, 1))
    write('index.json', idx)
    print('== the store: %d works (%d with an Arabic story, %d with an Arabic logo, %d series with their episodes, %d without an IMDb id, %d not had), %d files, %.1f MB, in %.1f minutes (TMDB %d calls, Fanart.tv %d, %d asked again)' % (
        n['works'], n['with_ar_overview'], n['with_ar_logo'], n['series_eps'], n['no_imdb'], n['failed'], files, size / 1e6, idx['minutes'], _calls['tmdb'], _calls['fanart'], _calls['retries']), flush=True)
    if n['works'] < 100: sys.exit('error: too few works (%d): the store is not replaced' % n['works'])

if __name__ == '__main__': main()
