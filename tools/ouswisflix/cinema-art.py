#!/usr/bin/env python3
# tools/ouswisflix/cinema-art.py: Private Cinema's own pictures, drawn by this code (no photo, no film's still, no face,
# nothing of anyone's): the velvet backdrop of its pages and a scene for each of the ten moods, in their order.
#   python3 tools/ouswisflix/cinema-art.py   -> assets/cinema/bg.jpg (1920x1080), assets/cinema/mood-0.jpg .. mood-9.jpg (600x200)
# The same pictures each time (a fixed seed). Needs Pillow and numpy.
import math, os, random
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "assets", "cinema")
W, H = 600, 200

def grain(a, amt, seed):
    r = np.random.default_rng(seed).normal(0, amt, a.shape[:2])[..., None]
    return np.clip(a + r, 0, 255)

def vgrad(h, w, top, bot):
    t = np.linspace(0, 1, h)[:, None, None]
    return np.broadcast_to(np.array(top, float) * (1 - t) + np.array(bot, float) * t, (h, w, 3)).copy()

def glow(a, cx, cy, rx, ry, col, k):
    h, w = a.shape[:2]; y, x = np.mgrid[0:h, 0:w]
    d = ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2
    return a + np.exp(-d)[..., None] * np.array(col, float) * k

def to_img(a): return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))

def layer(img, draw_fn, blur=0, alpha=1.0):
    L = Image.new("RGBA", img.size, (0, 0, 0, 0)); draw_fn(ImageDraw.Draw(L))
    if blur: L = L.filter(ImageFilter.GaussianBlur(blur))
    if alpha < 1: L.putalpha(L.getchannel("A").point(lambda v: int(v * alpha)))
    return Image.alpha_composite(img.convert("RGBA"), L).convert("RGB")

def finish(img, seed, name):
    a = grain(np.asarray(img, float), 5, seed)
    h, w = a.shape[:2]; y, x = np.mgrid[0:h, 0:w]
    v = 1 - 0.45 * (((x - w / 2) / (w / 2)) ** 2 * 0.6 + ((y - h / 2) / (h / 2)) ** 2 * 0.4)
    to_img(a * np.clip(v, 0.35, 1)[..., None]).save(os.path.join(OUT, name), quality=90, optimize=True, progressive=True)

def mountains(d, base, amp, col, seed, w=W):
    rnd = random.Random(seed); pts = [(0, H)]
    ph = [rnd.random() * 6 for _ in range(3)]
    for x in range(0, w + 6, 6):
        y = base - amp * (0.55 * math.sin(x / 70 + ph[0]) + 0.3 * math.sin(x / 31 + ph[1]) + 0.15 * math.sin(x / 13 + ph[2]))
        pts.append((x, y))
    pts.append((w, H)); d.polygon(pts, fill=col)

def tree(d, x, base, hgt, col, rnd, wdt=3):
    d.line([(x, base), (x, base - hgt)], fill=col, width=wdt)
    def br(x0, y0, ang, ln, wd):
        if ln < 6 or wd < 1: return
        x1, y1 = x0 + math.cos(ang) * ln, y0 - math.sin(ang) * ln
        d.line([(x0, y0), (x1, y1)], fill=col, width=max(1, int(wd)))
        br(x1, y1, ang + rnd.uniform(0.3, 0.7), ln * 0.68, wd * 0.7); br(x1, y1, ang - rnd.uniform(0.3, 0.7), ln * 0.66, wd * 0.7)
    br(x, base - hgt * 0.55, math.pi / 2 + 0.5, hgt * 0.35, wdt - 1); br(x, base - hgt * 0.7, math.pi / 2 - 0.5, hgt * 0.32, wdt - 1); br(x, base - hgt, math.pi / 2, hgt * 0.25, wdt - 1)

def mood_mystery():   # a foggy night lane, one street lamp, a pale moon behind cloud
    a = vgrad(H, W, (18, 26, 40), (6, 8, 12)); a = glow(a, 470, 50, 90, 60, (120, 140, 170), 0.55); a = glow(a, 150, 95, 70, 80, (230, 190, 120), 0.6)
    img = to_img(a)
    img = layer(img, lambda d: [d.rectangle([0, 150, W, H], fill=(8, 9, 12, 255)), d.polygon([(0, 150), (230, 120), (600, 120), (600, 150)], fill=(14, 16, 22, 255))])
    img = layer(img, lambda d: [d.rectangle([146, 70, 152, 175], fill=(10, 10, 12, 255)), d.rectangle([136, 62, 162, 74], fill=(14, 13, 12, 255)), d.ellipse([140, 74, 158, 92], fill=(255, 226, 160, 255))])
    img = layer(img, lambda d: [d.ellipse([60, 60, 250, 220], fill=(255, 214, 140, 70))], blur=28)
    img = layer(img, lambda d: [d.rectangle([0, y, W, y + 18], fill=(150, 160, 180, 40)) for y in (110, 135, 160)], blur=14)
    return img

def mood_action():    # embers and a burst of fire light over a dark skyline
    a = vgrad(H, W, (20, 8, 4), (8, 4, 2)); a = glow(a, 330, 150, 220, 110, (255, 120, 30), 0.95); a = glow(a, 330, 160, 90, 60, (255, 210, 120), 0.8)
    img = to_img(a); rnd = random.Random(2)
    def city(d):
        x = 0
        while x < W:
            w = rnd.randint(26, 60); h = rnd.randint(30, 95); d.rectangle([x, H - h, x + w, H], fill=(6, 4, 3, 255)); x += w + rnd.randint(0, 6)
    img = layer(img, city)
    img = layer(img, lambda d: [d.ellipse([x, y, x + s, y + s], fill=(255, rnd.randint(150, 230), 80, 255)) for x, y, s in [(rnd.randint(0, W), rnd.randint(0, 150), rnd.randint(2, 5)) for _ in range(90)]], blur=1)
    return img

def mood_thrill():    # rain on a dark street, red and blue light streaks
    a = vgrad(H, W, (8, 8, 14), (3, 3, 6)); a = glow(a, 120, 110, 160, 90, (220, 20, 40), 0.6); a = glow(a, 480, 100, 160, 90, (30, 70, 230), 0.6)
    img = to_img(a); rnd = random.Random(3)
    img = layer(img, lambda d: [d.line([(x, y), (x - 6, y + 22)], fill=(200, 210, 240, 90), width=1) for x, y in [(rnd.randint(0, W + 20), rnd.randint(-20, H)) for _ in range(260)]])
    img = layer(img, lambda d: [d.rectangle([0, 160, W, H], fill=(4, 4, 6, 200)), d.rectangle([40, 166, 260, 170], fill=(230, 40, 60, 120)), d.rectangle([340, 170, 560, 174], fill=(50, 90, 255, 120))], blur=3)
    return img

def mood_funny():     # a warm stage: red curtain sides, a spotlight, confetti
    a = vgrad(H, W, (40, 18, 8), (16, 8, 4)); a = glow(a, 300, 130, 150, 120, (255, 220, 140), 0.9)
    img = to_img(a); rnd = random.Random(4)
    def curtains(d):
        for side in (0, 1):
            for k in range(7):
                x0 = (k * 18) if side == 0 else W - (k + 1) * 18
                c = 120 + (40 if k % 2 else 0); d.rectangle([x0, 0, x0 + 18, H], fill=(c, 14, 20, 255))
        d.rectangle([0, 0, W, 26], fill=(110, 12, 18, 255))
    img = layer(img, curtains)
    cols = [(255, 214, 90), (255, 120, 140), (120, 220, 255), (170, 255, 140), (255, 255, 255)]
    img = layer(img, lambda d: [d.rectangle([x, y, x + rnd.randint(3, 7), y + rnd.randint(2, 4)], fill=cols[rnd.randint(0, 4)] + (230,)) for x, y in [(rnd.randint(140, 460), rnd.randint(30, 190)) for _ in range(120)]])
    img = layer(img, lambda d: d.ellipse([220, 168, 380, 196], fill=(255, 230, 170, 120)), blur=8)
    return img

def mood_romantic():  # warm bokeh of string lights at dusk
    a = vgrad(H, W, (40, 14, 28), (14, 6, 10)); a = glow(a, 300, 90, 260, 120, (255, 120, 120), 0.35)
    img = to_img(a); rnd = random.Random(5)
    img = layer(img, lambda d: [d.ellipse([x - s, y - s, x + s, y + s], fill=(255, rnd.randint(150, 210), rnd.randint(120, 170), rnd.randint(60, 140))) for x, y, s in [(rnd.randint(0, W), rnd.randint(0, H), rnd.randint(8, 26)) for _ in range(70)]], blur=4)
    def strings(d):
        for k, (y0, sag) in enumerate([(30, 30), (60, 26)]):
            pts = [(x, y0 + sag * math.sin(math.pi * x / W)) for x in range(0, W + 1, 10)]; d.line(pts, fill=(30, 18, 14, 255), width=1)
            for x in range(10, W, 34): y = y0 + sag * math.sin(math.pi * x / W); d.ellipse([x - 3, y, x + 3, y + 6], fill=(255, 226, 160, 255))
    img = layer(img, strings)
    img = layer(img, lambda d: [d.ellipse([x - 10, y - 6, x + 10, y + 14], fill=(255, 200, 120, 90)) for x in range(10, W, 34) for y in (30 + 30 * math.sin(math.pi * x / W),)], blur=6)
    return img

def mood_epic():      # mountain ranges under a gold sunrise, banners on a ridge
    a = vgrad(H, W, (60, 34, 16), (16, 10, 6)); a = glow(a, 300, 120, 200, 70, (255, 196, 110), 0.9)
    img = to_img(a)
    img = layer(img, lambda d: mountains(d, 120, 34, (70, 46, 30, 255), 6))
    img = layer(img, lambda d: mountains(d, 150, 30, (36, 24, 16, 255), 7))
    img = layer(img, lambda d: mountains(d, 182, 18, (12, 8, 6, 255), 8))
    def banners(d):
        for x in (120, 160, 420, 470):
            d.line([(x, 175), (x, 120)], fill=(10, 7, 5, 255), width=2); d.polygon([(x, 120), (x + 22, 126), (x, 134)], fill=(150, 24, 28, 255))
    img = layer(img, banners)
    return img

def mood_scary():     # dead trees, a full moon, red mist
    a = vgrad(H, W, (14, 10, 16), (4, 2, 4)); a = glow(a, 430, 60, 60, 60, (220, 220, 200), 0.6)
    img = to_img(a); rnd = random.Random(7)
    img = layer(img, lambda d: d.ellipse([400, 30, 460, 90], fill=(236, 232, 214, 255)))
    img = layer(img, lambda d: [tree(d, x, H, rnd.randint(110, 170), (4, 3, 4, 255), rnd, 4) for x in (70, 160, 250, 520, 580)])
    img = layer(img, lambda d: [d.rectangle([0, y, W, y + 26], fill=(150, 14, 20, 70)) for y in (140, 168)], blur=16)
    img = layer(img, lambda d: d.rectangle([0, 186, W, H], fill=(3, 2, 3, 255)))
    return img

def mood_true():      # old paper, a strip of film, light through a window, sepia
    a = vgrad(H, W, (70, 52, 34), (30, 22, 14)); a = glow(a, 450, 40, 200, 120, (255, 220, 160), 0.5)
    img = to_img(a); rnd = random.Random(8)
    img = layer(img, lambda d: [d.polygon([(380 + k * 40, 0), (420 + k * 40, 0), (300 + k * 40, H), (250 + k * 40, H)], fill=(255, 230, 180, 40)) for k in range(3)], blur=10)
    def film(d):
        d.polygon([(0, 120), (W, 70), (W, 130), (0, 180)], fill=(18, 14, 10, 255))
        for k in range(0, W, 22):
            y = 120 - 50 * k / W
            d.rectangle([k + 4, y + 4, k + 12, y + 10], fill=(200, 176, 130, 255)); d.rectangle([k + 4, y + 50, k + 12, y + 56], fill=(200, 176, 130, 255))
        for k in range(30, W, 120):
            y = 120 - 50 * k / W; d.rectangle([k, y + 15, k + 90, y + 45], fill=(120, 96, 64, 255))
    img = layer(img, film)
    img = layer(img, lambda d: [d.line([(rnd.randint(0, W), 0), (rnd.randint(0, W), H)], fill=(255, 240, 210, 18), width=1) for _ in range(12)])
    return img

def mood_feelgood():  # a soft sunset over gentle hills
    a = vgrad(H, W, (250, 170, 110), (120, 60, 60)); a = glow(a, 300, 130, 70, 50, (255, 240, 200), 1.0)
    img = to_img(a)
    img = layer(img, lambda d: d.ellipse([262, 100, 338, 176], fill=(255, 236, 190, 255)))
    img = layer(img, lambda d: mountains(d, 150, 14, (150, 70, 70, 255), 9))
    img = layer(img, lambda d: mountains(d, 172, 12, (90, 40, 50, 255), 10))
    img = layer(img, lambda d: mountains(d, 190, 8, (46, 22, 30, 255), 11))
    img = layer(img, lambda d: [d.arc([x, 40 + (x % 30), x + 14, 50 + (x % 30)], 200, 340, fill=(60, 30, 30, 255), width=2) for x in (180, 205, 410)])
    return img

def mood_surprise():  # a violet night sky, stars and shooting stars
    a = vgrad(H, W, (30, 14, 54), (8, 4, 18)); a = glow(a, 420, 140, 220, 90, (160, 60, 220), 0.45)
    img = to_img(a); rnd = random.Random(10)
    img = layer(img, lambda d: [d.ellipse([x, y, x + s, y + s], fill=(255, 255, 255, rnd.randint(120, 255))) for x, y, s in [(rnd.randint(0, W), rnd.randint(0, H), rnd.choice((1, 1, 2, 2, 3))) for _ in range(220)]])
    img = layer(img, lambda d: [d.line([(x, y), (x - 90, y + 36)], fill=(255, 236, 200, 200), width=2) for x, y in ((430, 30), (250, 60), (560, 90))], blur=1)
    img = layer(img, lambda d: [d.ellipse([x - 5, y - 5, x + 5, y + 5], fill=(255, 250, 230, 255)) for x, y in ((430, 30), (250, 60), (560, 90))], blur=2)
    img = layer(img, lambda d: mountains(d, 190, 8, (8, 4, 14, 255), 12))
    return img

def backdrop():       # the pages' ground (the approved design's): a deep maroon dark, red velvet folds at the sides, warmer below, gold dust
    BW, BH = 1920, 1080
    y, x = np.mgrid[0:BH, 0:BW].astype(float)
    t = y / BH
    a = np.zeros((BH, BW, 3)) + (np.array([20, 12, 12], float)[None, None] * (1 - t[..., None]) + np.array([40, 20, 20], float)[None, None] * t[..., None])
    a = glow(a, 960, 640, 1000, 480, (10, 4, 4), 1.0)
    for side, w, amp in ((0, 520, 0.22), (1, 380, 0.16)):
        dist = x if side == 0 else (BW - 1 - x)
        k = np.clip(1 - dist / w, 0, 1) ** 1.3
        fold = 0.5 + 0.5 * np.sin(dist / 24 + (0 if side == 0 else 1.3)) * np.sin(dist / 57 + 0.7)
        a += (k * (0.45 + 0.55 * fold) * (0.7 + 0.3 * t) * amp)[..., None] * np.array([120, 16, 24], float)
    a = glow(a, 240, 1020, 700, 280, (60, 20, 16), 0.5)
    a = glow(a, 1760, 260, 420, 420, (40, 28, 20), 0.3)
    a = glow(a, 960, -60, 900, 300, (40, 30, 18), 0.3)
    img = to_img(a); rnd = random.Random(11)
    img = layer(img, lambda d: [d.ellipse([px, py, px + s, py + s], fill=(240, 212, 156, rnd.randint(40, 150))) for px, py, s in [(rnd.randint(0, BW), rnd.randint(0, BH), rnd.choice((1, 2, 2, 3))) for _ in range(380)]], blur=1)
    a = grain(np.asarray(img, float), 3, 11)
    v = 1 - 0.25 * (((x - BW / 2) / (BW / 2)) ** 2 * 0.5 + ((y - BH / 2) / (BH / 2)) ** 2 * 0.5)
    # (Majid 380: the app dims every backdrop for its words; this ground is made brighter by as much, per colour, so on the
    #  screen it comes out as the approved design's: build 380 showed (19, 16, 13) where the design has (42, 22, 23))
    gain = np.array([42 / 19.0, 22 / 15.5, 23 / 13.3])
    to_img(a * np.clip(v, 0.5, 1)[..., None] * gain).save(os.path.join(OUT, "bg.jpg"), quality=88, optimize=True, progressive=True)

MOODS = [mood_mystery, mood_action, mood_thrill, mood_funny, mood_romantic, mood_epic, mood_scary, mood_true, mood_feelgood, mood_surprise]

if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for i, f in enumerate(MOODS): finish(f(), 100 + i, "mood-%d.jpg" % i)
    backdrop()
    print("cinema art:", ", ".join(sorted(os.listdir(OUT))))
