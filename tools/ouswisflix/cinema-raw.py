#!/usr/bin/env python3
# tools/ouswisflix/cinema-raw.py: Private Cinema's ornaments from Majid's own raw pictures (transparent PNGs, his
# originals): each trimmed to what it shows and sized for the TV. Usage:
#   python3 tools/ouswisflix/cinema-raw.py <folder of the raw pictures, named as below>   -> assets/cinema/*.png
# The raw names: seal map starframe reel strip qframe moods backdrop laurel cardframe timer icons clapemblem
# reelemblem crown ticket playmedal icon-true icon-surprise rating moodscenes tabbar (.png; backdrop .jpg)
import os, sys
import numpy as np
from PIL import Image, ImageFilter

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "assets", "cinema")

def load(d, n):
    for e in (".png", ".jpg"):
        p = os.path.join(d, n + e)
        if os.path.exists(p): return Image.open(p).convert("RGBA")
    raise SystemExit("missing raw picture: " + n)

def trim(im, pad=4):
    a = np.asarray(im)[..., 3]; ys, xs = np.where(a > 12)
    if not len(xs): return im
    return im.crop((max(0, xs.min() - pad), max(0, ys.min() - pad), min(im.width, xs.max() + pad + 1), min(im.height, ys.max() + pad + 1)))

def fit(im, mx):
    s = min(1.0, mx / max(im.size)); return im.resize((max(1, int(im.width * s)), max(1, int(im.height * s))), Image.LANCZOS) if s < 1 else im

def save(im, name, mx):
    fit(trim(im), mx).save(os.path.join(OUT, name), optimize=True)

if __name__ == "__main__":
    d = sys.argv[1]
    save(load(d, "seal"), "seal-raw.png", 600)          # the seal: the real country and day on velvet over its plain middle
    save(load(d, "map"), "map-raw.png", 1000)           # the gold map with its glowing lines; the real flags over it
    save(load(d, "starframe"), "star-frame-raw.png", 480)
    save(load(d, "reel"), "reel-raw.png", 420)
    save(load(d, "strip"), "strip-raw.png", 1400)
    save(load(d, "timer"), "timer-raw.png", 320)
    save(load(d, "laurel"), "laurel-raw.png", 200)
    save(load(d, "clapemblem"), "door-after.png", 160); save(load(d, "reelemblem"), "door-harvest.png", 160)
    save(load(d, "playmedal"), "door-guess.png", 160); save(load(d, "crown"), "crown-raw.png", 160); save(load(d, "ticket"), "ticket-raw.png", 160)
    q = load(d, "qframe"); a = np.asarray(q)[..., 3]; ys, xs = np.where(a > 12); x0, x1, y0, y1 = xs.min(), xs.max(), ys.min(), ys.max()
    cw, ch = int((x1 - x0) * 0.26), int((y1 - y0) * 0.3)   # the framed box: its corner, its top emblem (the box is drawn at any size)
    save(q.crop((x0, y0, x0 + cw, y0 + ch)), "qcorner-raw.png", 260)
    mid = (x0 + x1) // 2; save(q.crop((mid - int((x1 - x0) * 0.14), y0 - 30, mid + int((x1 - x0) * 0.14), y0 + int((y1 - y0) * 0.16))), "qemblem-raw.png", 260)
    m = load(d, "moods"); W, H = m.size; order = [1, 0, 5, 2, 3, 4, 6, -1, 7, -2]   # (the sheet: action, mystery, funny, romantic / epic, thrill, scary, feel-good)
    cells = [m.crop((c * W // 4, r * H // 2, (c + 1) * W // 4, (r + 1) * H // 2)) for r in range(2) for c in range(4)]
    for place, k in enumerate(order):
        if k >= 0: save(cells[k], "mood-icon-%d.png" % place, 128)
    ic = load(d, "icons"); al = np.asarray(ic)[..., 3] > 40   # (the icons' sheet: each icon found by the gaps around it, rows then columns)
    def runs(v, gap):
        out, on, st, last = [], False, 0, 0
        for i, x in enumerate(v):
            if x and not on: on, st = True, i
            if x: last = i
            if on and not x and i - last > gap: out.append((st, last)); on = False
        if on: out.append((st, last))
        return out
    boxes = []
    for (r0, r1) in runs(al.any(axis=1), 12):
        for (c0, c1) in runs(al[r0:r1 + 1].any(axis=0), 12): boxes.append((c0, r0, c1 + 1, r1 + 1))
    names = ["i-play", "i-star", "i-clock", "i-heart", "i-pin", "i-share", "i-qr", "i-arrows", "i-ok", "i-back"]
    for nm, bx in zip(names, boxes): save(ic.crop(bx), nm + ".png", 160)
    print("icons found:", len(boxes))
    save(load(d, "icon-true"), "mood-icon-7.png", 128); save(load(d, "icon-surprise"), "mood-icon-9.png", 128); save(load(d, "rating"), "rating-raw.png", 200)
    sc = load(d, "moodscenes").convert("RGB")   # (the ten moods' scenes, his sheet: each picture inside its frame, the words under it left out)
    X0, Y0 = [25, 353, 681, 1009], [68, 292, 514]; at = {(0, 0): 1, (1, 0): 0, (2, 0): 3, (3, 0): 4, (0, 1): 5, (1, 1): 2, (2, 1): 6, (3, 1): 7, (1, 2): 9, (2, 2): 8}
    for (c, r), place in at.items():
        cell = sc.crop((X0[c] + 7, Y0[r] + 7, X0[c] + 310 - 7, Y0[r] + 175 - 7)); w, h = cell.size; th = int(w / 3)   # (the tile is 3:1: the middle band)
        cell = cell.crop((0, (h - th) // 2, w, (h - th) // 2 + th)).resize((600, 200), Image.LANCZOS).filter(ImageFilter.UnsharpMask(radius=1.5, percent=60, threshold=2))
        cell.save(os.path.join(OUT, "mood-%d.jpg" % place), quality=90, optimize=True)
    tb = load(d, "tabbar")   # (the cinema's own sub-navigation, from his bar: a clean slice of the bar, a section's frame; the app's own bar never touched)
    tb.crop((560, 297, 572, 461)).resize((24, 164), Image.LANCZOS).save(os.path.join(OUT, "subnav-bar.png"), optimize=True)
    save(tb.crop((575, 350, 770, 410)), "subnav-slot.png", 400)
    st = trim(load(d, "strip"))   # (the film strip turned as the design lays it along the watched card's two sides)
    fit(trim(st.rotate(58, expand=True, resample=Image.BICUBIC)), 480).save(os.path.join(OUT, "strip-a.png"), optimize=True)
    fit(trim(st.transpose(Image.FLIP_LEFT_RIGHT).rotate(-58, expand=True, resample=Image.BICUBIC)), 480).save(os.path.join(OUT, "strip-b.png"), optimize=True)
    bg = np.asarray(load(d, "backdrop").convert("RGB").resize((1920, 1080), Image.LANCZOS), float)
    # (Majid 380: the app dims every backdrop for its words; made brighter by as much so the screen shows the picture as it is)
    Image.fromarray(np.clip(bg * 2.2, 0, 255).astype(np.uint8)).save(os.path.join(OUT, "bg.jpg"), quality=90, optimize=True, progressive=True)
    print("raw ornaments:", ", ".join(sorted(f for f in os.listdir(OUT) if "raw" in f or f.startswith(("mood-icon", "door-", "i-")))))
